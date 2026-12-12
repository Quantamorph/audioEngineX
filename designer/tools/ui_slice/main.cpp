// ae_ui_slice - slice UI controls out of a generated elements layer.
//
// Prototype utility for the Designer UI-generation workflow: an AI model
// (or a human) writes a JSON manifest naming each logical control and its
// approximate box in the elements image; this tool deterministically crops
// each region (snapped to actual alpha content + padding) into PNG assets.
//
// Modes:
//   ae_ui_slice analyze <elements.png> [mergeDist] [alphaThresh]
//       Connected-component analysis of the alpha channel (components
//       closer than mergeDist px are merged - tick marks cluster with
//       their knob). Prints candidate boxes as JSON to stdout.
//   ae_ui_slice slice <elements.png> <manifest.json> <outDir>
//       Crops every manifest control to <outDir>/<name>.png and writes
//       <outDir>/slice-report.json with final boxes + relative pivots.
//
// Manifest schema (v1):
//   { "padding": 6, "snapMargin": 24, "alphaThreshold": 16, "snap": true,
//     "controls": [ { "name": "time", "type": "knob",
//                     "box": [x, y, w, h], "pivot": [x, y] }, ... ] }
// box/pivot are absolute pixels in the elements image. pivot is optional
// (knobs default to the alpha-content center). type is free-form
// (knob/fader/button/meter/led/decoration/...) and is echoed to the report.
// Per-control "snapMargin"/"padding"/"snap" override the globals;
// "snap": false crops the manifest box exactly (+padding) with no alpha
// search. The report carries per-slice "alphaCoverage" (opaque fraction).
// Slice mode warns on stderr when a snap region contains multiple alpha
// components (box may silently include neighbours). Analyze also writes
// a numbered-box overlay PNG next to the input (<name>_analyze.png).
//
// Windows-only for now (GDI+ PNG codec); a cross-platform codec
// (stb_image or Qt QImage) can replace the load/save layer later.

#include <ae/core/Json.h>

#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace Gdiplus;

namespace {

struct Image {
	int w = 0;
	int h = 0;
	std::vector<uint8_t> rgba; // top-down, 4 bytes/px (R,G,B,A)
};

std::wstring Widen(const char* s) {
	const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
	std::wstring w(static_cast<size_t>(n > 0 ? n - 1 : 0), L'\0');
	if (n > 1)
		MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
	return w;
}

bool LoadPng(const char* path, Image& out) {
	Bitmap bmp(Widen(path).c_str());
	if (bmp.GetLastStatus() != Ok) return false;
	const int w = static_cast<int>(bmp.GetWidth());
	const int h = static_cast<int>(bmp.GetHeight());
	BitmapData data;
	Rect rect(0, 0, w, h);
	if (bmp.LockBits(&rect, ImageLockModeRead, PixelFormat32bppARGB, &data) != Ok)
		return false;
	out.w = w;
	out.h = h;
	out.rgba.assign(static_cast<size_t>(w) * h * 4, 0);
	const uint8_t* src = static_cast<const uint8_t*>(data.Scan0);
	for (int y = 0; y < h; ++y) {
		const uint8_t* row = src + static_cast<size_t>(y) * data.Stride;
		uint8_t* dst = out.rgba.data() + static_cast<size_t>(y) * w * 4;
		for (int x = 0; x < w; ++x) {
			dst[x * 4 + 0] = row[x * 4 + 2]; // R
			dst[x * 4 + 1] = row[x * 4 + 1]; // G
			dst[x * 4 + 2] = row[x * 4 + 0]; // B
			dst[x * 4 + 3] = row[x * 4 + 3]; // A
		}
	}
	bmp.UnlockBits(&data);
	return true;
}

bool SaveBitmapPng(Bitmap& bmp, const std::wstring& wide) {
	CLSID encoder;
	UINT num = 0, size = 0;
	GetImageEncodersSize(&num, &size);
	std::vector<uint8_t> buf(size);
	GetImageEncoders(num, size, reinterpret_cast<ImageCodecInfo*>(buf.data()));
	for (UINT i = 0; i < num; ++i) {
		const auto* info = reinterpret_cast<const ImageCodecInfo*>(buf.data()) + i;
		if (std::wcscmp(info->MimeType, L"image/png") == 0) {
			encoder = info->Clsid;
			break;
		}
	}
	return bmp.Save(wide.c_str(), &encoder, nullptr) == Ok;
}

bool SavePng(const char* path, const Image& img, int x0, int y0, int cw, int ch) {
	Bitmap bmp(cw, ch, PixelFormat32bppARGB);
	BitmapData data;
	Rect rect(0, 0, cw, ch);
	if (bmp.LockBits(&rect, ImageLockModeWrite, PixelFormat32bppARGB, &data) != Ok)
		return false;
	for (int y = 0; y < ch; ++y) {
		uint8_t* row = static_cast<uint8_t*>(data.Scan0) +
					   static_cast<size_t>(y) * data.Stride;
		const uint8_t* src =
			img.rgba.data() + (static_cast<size_t>(y0 + y) * img.w + x0) * 4;
		for (int x = 0; x < cw; ++x) {
			row[x * 4 + 0] = src[x * 4 + 2];
			row[x * 4 + 1] = src[x * 4 + 1];
			row[x * 4 + 2] = src[x * 4 + 0];
			row[x * 4 + 3] = src[x * 4 + 3];
		}
	}
	bmp.UnlockBits(&data);
	return SaveBitmapPng(bmp, Widen(path));
}

inline uint8_t AlphaAt(const Image& img, int x, int y) {
	return img.rgba[(static_cast<size_t>(y) * img.w + x) * 4 + 3];
}

// --- analyze -----------------------------------------------------------------

struct Comp {
	int x0, y0, x1, y1; // inclusive bbox
	int pixels = 0;
	double cx = 0, cy = 0; // centroid sums
};

int RunAnalyze(const char* path, int mergeDist, int thresh) {
	Image img;
	if (!LoadPng(path, img)) {
		std::fprintf(stderr, "error: cannot load %s\n", path);
		return 1;
	}
	const int w = img.w, h = img.h;
	// Alpha coverage stats (helps pick a threshold when glow is present).
	for (int t : {16, 64, 128, 200, 250}) {
		long long n = 0;
		for (size_t i = 3; i < img.rgba.size(); i += 4)
			if (img.rgba[i] > t) ++n;
		std::fprintf(stderr, "alpha>%d: %.1f%%\n", t,
					 100.0 * static_cast<double>(n) / (w * h));
	}
	std::vector<uint8_t> mask(static_cast<size_t>(w) * h, 0);
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x)
			mask[static_cast<size_t>(y) * w + x] =
				AlphaAt(img, x, y) > thresh ? 1 : 0;
	std::vector<uint8_t> seen(mask.size(), 0);
	std::vector<Comp> comps;
	std::vector<int> stack;
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const size_t idx = static_cast<size_t>(y) * w + x;
			if (!mask[idx] || seen[idx]) continue;
			Comp c{x, y, x, y, 0, 0.0, 0.0};
			stack.clear();
			stack.push_back(static_cast<int>(idx));
			seen[idx] = 1;
			while (!stack.empty()) {
				const int cur = stack.back();
				stack.pop_back();
				const int cx = cur % w, cy = cur / w;
				++c.pixels;
				c.cx += cx;
				c.cy += cy;
				if (cx < c.x0) c.x0 = cx;
				if (cx > c.x1) c.x1 = cx;
				if (cy < c.y0) c.y0 = cy;
				if (cy > c.y1) c.y1 = cy;
				const int nb[4] = {cur - 1, cur + 1, cur - w, cur + w};
				const int nx[4] = {cx - 1, cx + 1, cx, cx};
				const int ny[4] = {cy, cy, cy - 1, cy + 1};
				for (int k = 0; k < 4; ++k) {
					if (nx[k] < 0 || nx[k] >= w || ny[k] < 0 || ny[k] >= h)
						continue;
					const size_t ni = static_cast<size_t>(nb[k]);
					if (mask[ni] && !seen[ni]) {
						seen[ni] = 1;
						stack.push_back(static_cast<int>(ni));
					}
				}
			}
			comps.push_back(c);
		}
	}
	std::fprintf(stderr, "components: %zu (before merge)\n", comps.size());
	// Merge components whose bboxes are within mergeDist of each other.
	const int half = mergeDist / 2;
	bool changed = true;
	while (changed) {
		changed = false;
		for (size_t i = 0; i < comps.size() && !changed; ++i) {
			for (size_t j = i + 1; j < comps.size(); ++j) {
				const Comp& a = comps[i];
				const Comp& b = comps[j];
				if (a.x0 - half <= b.x1 + half && b.x0 - half <= a.x1 + half &&
					a.y0 - half <= b.y1 + half && b.y0 - half <= a.y1 + half) {
					Comp m;
					m.x0 = std::min(a.x0, b.x0);
					m.y0 = std::min(a.y0, b.y0);
					m.x1 = std::max(a.x1, b.x1);
					m.y1 = std::max(a.y1, b.y1);
					m.pixels = a.pixels + b.pixels;
					m.cx = a.cx + b.cx;
					m.cy = a.cy + b.cy;
					comps[i] = m;
					comps.erase(comps.begin() + static_cast<long>(j));
					changed = true;
					break;
				}
			}
		}
	}
	std::sort(comps.begin(), comps.end(), [](const Comp& a, const Comp& b) {
		return a.y0 != b.y0 ? a.y0 < b.y0 : a.x0 < b.x0;
	});
	std::fprintf(stderr, "components: %zu (after merge %d)\n", comps.size(),
				 mergeDist);
	// Annotated overlay: numbered boxes on a copy of the elements image,
	// saved next to the input as <name>_analyze.png for visual mapping
	// (component number i+1 corresponds to the i-th JSON entry below).
	{
		Bitmap bmp(w, h, PixelFormat32bppARGB);
		BitmapData data;
		Rect rect(0, 0, w, h);
		if (bmp.LockBits(&rect, ImageLockModeWrite, PixelFormat32bppARGB,
						 &data) == Ok) {
			for (int y = 0; y < h; ++y)
				std::memcpy(static_cast<uint8_t*>(data.Scan0) +
								static_cast<size_t>(y) * data.Stride,
							&img.rgba[static_cast<size_t>(y) * w * 4],
							static_cast<size_t>(w) * 4);
			bmp.UnlockBits(&data);
			Graphics g(&bmp);
			Pen pen(Color(255, 255, 0, 0), 2.0f);
			SolidBrush brush(Color(255, 255, 0, 0));
			Font font(L"Arial", 14.0f, FontStyleBold);
			for (size_t i = 0; i < comps.size(); ++i) {
				const Comp& c = comps[i];
				g.DrawRectangle(&pen, c.x0, c.y0, c.x1 - c.x0 + 1,
								c.y1 - c.y0 + 1);
				const std::wstring label = std::to_wstring(i + 1);
				g.DrawString(label.c_str(), -1, &font,
							 PointF(static_cast<REAL>(c.x0 + 2),
									static_cast<REAL>(c.y0 + 2)),
							 &brush);
			}
			std::string outPath = path;
			const size_t dot = outPath.find_last_of('.');
			if (dot != std::string::npos) outPath.erase(dot);
			outPath += "_analyze.png";
			if (SaveBitmapPng(bmp, Widen(outPath.c_str())))
				std::fprintf(stderr, "overlay: %s\n", outPath.c_str());
		}
	}
	ae::Json arr = ae::Json::Array();
	for (const Comp& c : comps) {
		ae::Json o = ae::Json::Object();
		ae::Json box = ae::Json::Array();
		box.PushBack(ae::Json(c.x0));
		box.PushBack(ae::Json(c.y0));
		box.PushBack(ae::Json(c.x1 - c.x0 + 1));
		box.PushBack(ae::Json(c.y1 - c.y0 + 1));
		o.Set("box", box);
		o.Set("pixels", ae::Json(c.pixels));
		ae::Json cen = ae::Json::Array();
		cen.PushBack(ae::Json(std::round(c.cx / c.pixels)));
		cen.PushBack(ae::Json(std::round(c.cy / c.pixels)));
		o.Set("centroid", cen);
		arr.PushBack(o);
	}
	const ae::String dump = arr.Dump(true);
	std::printf("%s\n", dump.CStr());
	return 0;
}

// --- slice -------------------------------------------------------------------

// Connected-component labels over alpha>thresh (4-connectivity).
// labels[i] = component id+1, 0 = background. Returns component count.
int LabelComponents(const Image& img, int thresh, std::vector<int>& labels) {
	const int w = img.w, h = img.h;
	labels.assign(static_cast<size_t>(w) * h, 0);
	std::vector<int> stack;
	int count = 0;
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const size_t idx = static_cast<size_t>(y) * w + x;
			if (labels[idx] != 0 || AlphaAt(img, x, y) <= thresh) continue;
			++count;
			stack.clear();
			stack.push_back(static_cast<int>(idx));
			labels[idx] = count;
			while (!stack.empty()) {
				const int cur = stack.back();
				stack.pop_back();
				const int cx = cur % w, cy = cur / w;
				const int nb[4] = {cur - 1, cur + 1, cur - w, cur + w};
				const int nx[4] = {cx - 1, cx + 1, cx, cx};
				const int ny[4] = {cy, cy, cy - 1, cy + 1};
				for (int k = 0; k < 4; ++k) {
					if (nx[k] < 0 || nx[k] >= w || ny[k] < 0 || ny[k] >= h)
						continue;
					const size_t ni = static_cast<size_t>(nb[k]);
					if (labels[ni] == 0 && AlphaAt(img, nx[k], ny[k]) > thresh) {
						labels[ni] = count;
						stack.push_back(static_cast<int>(ni));
					}
				}
			}
		}
	}
	return count;
}

bool ReadBox(const ae::Json* v, int out[4]) {
	if (!v || !v->IsArray() || v->Size() != 4) return false;
	for (int i = 0; i < 4; ++i) out[i] = static_cast<int>(v->At(i).AsNumber());
	return true;
}

int RunSlice(const char* pngPath, const char* manifestPath, const char* outDir) {
	Image img;
	if (!LoadPng(pngPath, img)) {
		std::fprintf(stderr, "error: cannot load %s\n", pngPath);
		return 1;
	}
	FILE* f = std::fopen(manifestPath, "rb");
	if (!f) {
		std::fprintf(stderr, "error: cannot open %s\n", manifestPath);
		return 1;
	}
	std::string text;
	char buf[8192];
	size_t n;
	while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, n);
	std::fclose(f);
	auto parsed = ae::Json::Parse(text);
	if (!parsed) {
		std::fprintf(stderr, "error: manifest parse failed\n");
		return 1;
	}
	const ae::Json& root = parsed.Value();
	auto getNum = [&](const char* key, double dflt) {
		const ae::Json* v = root.Find(key);
		return v && v->IsNumber() ? v->AsNumber() : dflt;
	};
	const int padding = static_cast<int>(getNum("padding", 6));
	const int snapMargin = static_cast<int>(getNum("snapMargin", 24));
	const int thresh = static_cast<int>(getNum("alphaThreshold", 16));
	const ae::Json* snapRoot = root.Find("snap");
	const bool globalSnap =
		!(snapRoot && snapRoot->IsBool() && !snapRoot->AsBool());
	// Component labels for multi-component snap-region warnings.
	std::vector<int> labels;
	LabelComponents(img, thresh, labels);
	const ae::Json* controls = root.Find("controls");
	if (!controls || !controls->IsArray()) {
		std::fprintf(stderr, "error: manifest has no controls array\n");
		return 1;
	}
	CreateDirectoryA(outDir, nullptr);
	ae::Json report = ae::Json::Array();
	int failures = 0;
	for (size_t i = 0; i < controls->Size(); ++i) {
		const ae::Json& c = controls->At(i);
		const ae::Json* nameV = c.Find("name");
		const ae::Json* typeV = c.Find("type");
		const std::string name =
			nameV && nameV->IsString() ? nameV->AsString().Std() : "control";
		const std::string type =
			typeV && typeV->IsString() ? typeV->AsString().Std() : "";
		int box[4] = {0, 0, 0, 0};
		if (!ReadBox(c.Find("box"), box)) {
			std::fprintf(stderr, "skip %s: bad box\n", name.c_str());
			++failures;
			continue;
		}
		// Per-control "padding" overrides the global value.
		const ae::Json* padV = c.Find("padding");
		const int cPad = padV && padV->IsNumber()
							 ? static_cast<int>(padV->AsNumber())
							 : padding;
		// Per-control "snap" (bool) overrides the global value;
		// snap:false = exact crop of the manifest box (+padding).
		const ae::Json* snapCtl = c.Find("snap");
		const bool cSnapOn = snapCtl && snapCtl->IsBool()
								 ? snapCtl->AsBool()
								 : globalSnap;
		int fx0, fy0, fx1, fy1;
		int ax0, ay0, ax1, ay1;
		if (!cSnapOn) {
			fx0 = std::max(0, box[0] - cPad);
			fy0 = std::max(0, box[1] - cPad);
			fx1 = std::min(img.w - 1, box[0] + box[2] - 1 + cPad);
			fy1 = std::min(img.h - 1, box[1] + box[3] - 1 + cPad);
			ax0 = box[0];
			ay0 = box[1];
			ax1 = box[0] + box[2] - 1;
			ay1 = box[1] + box[3] - 1;
		} else {
			// Search region = manifest box expanded by snapMargin
			// (per-control "snapMargin" overrides the global value).
			const ae::Json* snapV = c.Find("snapMargin");
			const int cSnap = snapV && snapV->IsNumber()
								  ? static_cast<int>(snapV->AsNumber())
								  : snapMargin;
			const int sx0 = std::max(0, box[0] - cSnap);
			const int sy0 = std::max(0, box[1] - cSnap);
			const int sx1 = std::min(img.w - 1, box[0] + box[2] - 1 + cSnap);
			const int sy1 = std::min(img.h - 1, box[1] + box[3] - 1 + cSnap);
			// Warn when the snap region spans multiple components: the
			// alpha bbox below would silently include neighbours.
			{
				std::vector<int> seen;
				for (int y = sy0; y <= sy1; ++y)
					for (int x = sx0; x <= sx1; ++x) {
						const int lab =
							labels[static_cast<size_t>(y) * img.w + x];
						if (lab > 0 &&
							std::find(seen.begin(), seen.end(), lab) ==
								seen.end())
							seen.push_back(lab);
					}
				if (seen.size() > 1)
					std::fprintf(stderr,
								 "warn %s: snap region contains %zu "
								 "components - box may include neighbours "
								 "(try snapMargin:0 or snap:false)\n",
								 name.c_str(), seen.size());
			}
			// Alpha content bbox inside the search region.
			ax0 = sx1 + 1; ay0 = sy1 + 1; ax1 = sx0 - 1; ay1 = sy0 - 1;
			for (int y = sy0; y <= sy1; ++y)
				for (int x = sx0; x <= sx1; ++x)
					if (AlphaAt(img, x, y) > thresh) {
						if (x < ax0) ax0 = x;
						if (x > ax1) ax1 = x;
						if (y < ay0) ay0 = y;
						if (y > ay1) ay1 = y;
					}
			if (ax1 >= ax0) {
				fx0 = std::max(0, ax0 - cPad);
				fy0 = std::max(0, ay0 - cPad);
				fx1 = std::min(img.w - 1, ax1 + cPad);
				fy1 = std::min(img.h - 1, ay1 + cPad);
			} else {
				std::fprintf(stderr, "warn %s: no alpha in box, using manifest box\n",
								 name.c_str());
				fx0 = std::max(0, box[0]);
				fy0 = std::max(0, box[1]);
				fx1 = std::min(img.w - 1, box[0] + box[2] - 1);
				fy1 = std::min(img.h - 1, box[1] + box[3] - 1);
				ax0 = fx0; ay0 = fy0; ax1 = fx1; ay1 = fy1;
			}
		}
		const int cw = fx1 - fx0 + 1, ch = fy1 - fy0 + 1;
		// Opaque fraction of the crop (alpha > threshold).
		double coverage = 0.0;
		{
			long long opaque = 0;
			for (int y = fy0; y <= fy1; ++y)
				for (int x = fx0; x <= fx1; ++x)
					if (AlphaAt(img, x, y) > thresh) ++opaque;
			coverage = static_cast<double>(opaque) /
					   static_cast<double>(cw * ch);
		}
		const std::string outPath =
			std::string(outDir) + "/" + name + ".png";
		if (!SavePng(outPath.c_str(), img, fx0, fy0, cw, ch)) {
			std::fprintf(stderr, "error: cannot save %s\n", outPath.c_str());
			++failures;
			continue;
		}
		// Pivot: manifest pivot (absolute) else alpha-content center.
		double px, py;
		const ae::Json* piv = c.Find("pivot");
		if (piv && piv->IsArray() && piv->Size() == 2) {
			px = piv->At(0).AsNumber() - fx0;
			py = piv->At(1).AsNumber() - fy0;
		} else {
			px = (ax0 + ax1) * 0.5 - fx0;
			py = (ay0 + ay1) * 0.5 - fy0;
		}
		ae::Json o = ae::Json::Object();
		o.Set("name", ae::Json(name.c_str()));
		o.Set("type", ae::Json(type.c_str()));
		o.Set("file", ae::Json((name + ".png").c_str()));
		ae::Json fb = ae::Json::Array();
		fb.PushBack(ae::Json(fx0));
		fb.PushBack(ae::Json(fy0));
		fb.PushBack(ae::Json(cw));
		fb.PushBack(ae::Json(ch));
		o.Set("box", fb);
		ae::Json pv = ae::Json::Array();
		pv.PushBack(ae::Json(std::round(px)));
		pv.PushBack(ae::Json(std::round(py)));
		o.Set("pivotRel", pv);
		o.Set("alphaCoverage",
			  ae::Json(std::round(coverage * 1000.0) / 1000.0));
		report.PushBack(o);
		std::printf("%-18s box=[%d,%d,%d,%d] pivotRel=[%.0f,%.0f] cov=%.2f\n",
					name.c_str(), fx0, fy0, cw, ch, px, py, coverage);
	}
	const std::string reportPath = std::string(outDir) + "/slice-report.json";
	FILE* rf = std::fopen(reportPath.c_str(), "wb");
	if (rf) {
		const std::string dump = report.Dump(true).Std();
		std::fwrite(dump.data(), 1, dump.size(), rf);
		std::fclose(rf);
	}
	std::printf("done: %zu controls, %d failures, report=%s\n",
				report.Size(), failures, reportPath.c_str());
	return failures == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
	GdiplusStartupInput gdiIn;
	ULONG_PTR gdiTok = 0;
	if (GdiplusStartup(&gdiTok, &gdiIn, nullptr) != Ok) {
		std::fprintf(stderr, "error: GdiplusStartup failed\n");
		return 1;
	}
	int rc = 2;
	if (argc >= 3 && std::strcmp(argv[1], "analyze") == 0) {
		const int merge = argc >= 4 ? std::atoi(argv[3]) : 16;
		const int thresh = argc >= 5 ? std::atoi(argv[4]) : 16;
		rc = RunAnalyze(argv[2], merge, thresh);
	} else if (argc >= 5 && std::strcmp(argv[1], "slice") == 0) {
		rc = RunSlice(argv[2], argv[3], argv[4]);
	} else {
		std::fprintf(stderr,
					 "usage:\n"
					 "  ae_ui_slice analyze <elements.png> [mergeDist] [alphaThresh]\n"
					 "  ae_ui_slice slice <elements.png> <manifest.json> <outDir>\n");
	}
	GdiplusShutdown(gdiTok);
	return rc;
}
