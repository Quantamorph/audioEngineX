#pragma once

// AeExampleEntry.h - shared CLAP + VST3 entry scaffolding for examples/.
//
// Each example's PluginEntry.cpp includes its processor header, defines the
// AE_EX_* macros below, then includes this header. The processor class
// (AE_EX_PROCESSOR_TYPE) must provide:
//
//   Prepare(const ae::ProcessSpec&) / Process(ae::AudioBufferF&) / Reset()
//   SetParameter(i32, f32) / GetParameter(i32) / NumParameters()
//   Parameters() -> const std::vector<ae::plugin::PluginParameter>&
//   NoteOn(int note, float velocity) / NoteOff(int note)   (no-op for effects)
//   ProcessBlock(const float* const* inputs, float* const* outputs,
//                u32 numChannels, u32 frames)              (zero-copy core;
//                inputs may be nullptr for synths)
//
// This header is the hand-written equivalent of the entry code the Designer
// generates into exported bundles (engine/Project/src/ExportBundle.cpp):
// CLAP with params + state + note-ports, VST3 single-component effect with
// RangeParameters, note events and getState/setState. AAX/AU entries are not
// included here - use the Designer export for those formats.

#include <ae/audio/AudioBuffer.h>
#include <ae/core/Types.h>
#include <ae/plugin/PluginParameter.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#ifndef AE_EX_PROCESSOR_TYPE
#error "Define AE_EX_PROCESSOR_TYPE before including AeExampleEntry.h"
#endif
#ifndef AE_EX_NAME
#define AE_EX_NAME "Example"
#endif
#ifndef AE_EX_VENDOR
#define AE_EX_VENDOR "audioEngine"
#endif
#ifndef AE_EX_URL
#define AE_EX_URL "https://audioengine.local"
#endif
#ifndef AE_EX_EMAIL
#define AE_EX_EMAIL ""
#endif
#ifndef AE_EX_VERSION
#define AE_EX_VERSION "1.0.0"
#endif
#ifndef AE_EX_DESCRIPTION
#define AE_EX_DESCRIPTION ""
#endif
#ifndef AE_EX_CLAP_ID
#define AE_EX_CLAP_ID "com.audioengine.examples.example"
#endif
#ifndef AE_EX_VST3_UID
#define AE_EX_VST3_UID 0xAE6A0001, 0xAE6A0002, 0xAE6A0003, 0xAE6A0004
#endif
#ifndef AE_EX_VST3_CATEGORY
#define AE_EX_VST3_CATEGORY "Fx"
#endif
#ifndef AE_EX_NUM_INPUTS
#define AE_EX_NUM_INPUTS 2
#endif
#ifndef AE_EX_NUM_OUTPUTS
#define AE_EX_NUM_OUTPUTS 2
#endif
#ifndef AE_EX_IS_SYNTH
#define AE_EX_IS_SYNTH 0
#endif
#ifndef AE_EX_CLAP_FEATURES
#define AE_EX_CLAP_FEATURES "audio-effect"
#endif
#ifndef AE_EX_HAS_EDITOR
#define AE_EX_HAS_EDITOR 0
#endif

namespace ae::examples::detail {

// Channel count the processor is prepared for (max of in/out, at least 1).
constexpr int kChannels = (AE_EX_NUM_INPUTS > AE_EX_NUM_OUTPUTS ? AE_EX_NUM_INPUTS
																 : AE_EX_NUM_OUTPUTS) < 1
							  ? 1
							  : (AE_EX_NUM_INPUTS > AE_EX_NUM_OUTPUTS ? AE_EX_NUM_INPUTS
																	   : AE_EX_NUM_OUTPUTS);

// Hard cap on channels gathered per block (examples are stereo; 16 is ample).
constexpr uint32_t kMaxChannels = 16;

} // namespace ae::examples::detail

#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
// ---------------------------------------------------------------------------
// Minimal plugin editor (scaffold, opt-in via AE_EX_HAS_EDITOR=1)
//
// PaintAeEditor() records a display list (rects, circles, lines, paths,
// text) - the same shape as ae::gfx::Canvas, kept self-contained here so
// the example entry stays dependency-free. On Windows the list is replayed
// with GDI into a double-buffered child window (CLAP clap.gui + VST3
// IPlugView share it); on macOS/Linux creation currently returns false
// (NSView/X11 glue is the documented next step - see AGENTS.md in exported
// bundles). Replace the PaintAeEditor() body with custom drawing for real
// UIs: EQ curves are FillPath/StrokePath over sampled points, knobs are
// circles + indicator lines, and so on. Dragging a knob vertically (or
// mouse wheel over it) edits its parameter through the callbacks below.
// ---------------------------------------------------------------------------
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#undef DrawText
#undef CreateWindow
#endif
#include <string>
#include <utility>

#include <ae/dsp/LevelMeter.h>
#include <ae/dsp/SpectrumAnalyzer.h>

namespace ae::examples::detail {

struct AePt {
	float x = 0.0f;
	float y = 0.0f;
};

struct AeColor {
	uint8_t r = 0;
	uint8_t g = 0;
	uint8_t b = 0;
	uint8_t a = 255;
};

enum class AeCmdKind : uint8_t { Rect, Circle, Line, Path, Text };

struct AeDrawCmd {
	AeCmdKind kind = AeCmdKind::Rect;
	AeColor color{};
	// Rect: x,y,w,h | Circle: cx,cy,r | Line: x0,y0,x1,y1 | Text: x,y.
	float x0 = 0.0f;
	float y0 = 0.0f;
	float x1 = 0.0f;
	float y1 = 0.0f;
	float strokeWidth = 1.0f;
	bool filled = true;
	bool closed = false;
	std::vector<AePt> points; // Path vertices, in order
	std::string text;		  // Text payload
	float fontSize = 12.0f;
};

struct AeEditorCanvas {
	std::vector<AeDrawCmd> cmds;

	void Clear() { cmds.clear(); }

	void FillRect(float x, float y, float w, float h, AeColor c) {
		AeDrawCmd cmd;
		cmd.kind = AeCmdKind::Rect;
		cmd.color = c;
		cmd.x0 = x;
		cmd.y0 = y;
		cmd.x1 = w;
		cmd.y1 = h;
		cmds.push_back(std::move(cmd));
	}
	void FillCircle(float cx, float cy, float r, AeColor c) {
		AeDrawCmd cmd;
		cmd.kind = AeCmdKind::Circle;
		cmd.color = c;
		cmd.x0 = cx;
		cmd.y0 = cy;
		cmd.x1 = r;
		cmds.push_back(std::move(cmd));
	}
	void DrawLine(float x0, float y0, float x1, float y1, AeColor c,
				  float strokeWidth = 1.0f) {
		AeDrawCmd cmd;
		cmd.kind = AeCmdKind::Line;
		cmd.color = c;
		cmd.x0 = x0;
		cmd.y0 = y0;
		cmd.x1 = x1;
		cmd.y1 = y1;
		cmd.strokeWidth = strokeWidth;
		cmds.push_back(std::move(cmd));
	}
	void FillPath(const std::vector<AePt>& points, AeColor c) {
		AeDrawCmd cmd;
		cmd.kind = AeCmdKind::Path;
		cmd.color = c;
		cmd.points = points;
		cmd.closed = true;
		cmd.filled = true;
		cmds.push_back(std::move(cmd));
	}
	void StrokePath(const std::vector<AePt>& points, AeColor c,
					float strokeWidth = 1.0f, bool closed = false) {
		AeDrawCmd cmd;
		cmd.kind = AeCmdKind::Path;
		cmd.color = c;
		cmd.strokeWidth = strokeWidth;
		cmd.points = points;
		cmd.closed = closed;
		cmd.filled = false;
		cmds.push_back(std::move(cmd));
	}
	void DrawText(float x, float y, const std::string& text, float fontSize,
				  AeColor c) {
		AeDrawCmd cmd;
		cmd.kind = AeCmdKind::Text;
		cmd.color = c;
		cmd.x0 = x;
		cmd.y0 = y;
		cmd.text = text;
		cmd.fontSize = fontSize;
		cmds.push_back(std::move(cmd));
	}
};

struct AeKnobHit {
	float cx = 0.0f;
	float cy = 0.0f;
	float r = 0.0f;
	uint32_t param = 0;
};

// Parameter access for the editor. Values are real-world (denormalized);
// the editor converts to/from normalized for knob angles and dragging.
// name() must return a pointer valid for the duration of the call (the
// paint code copies it immediately).
struct AeEditorParams {
	uint32_t count = 0;
	const char* (*name)(void* ctx, uint32_t i) = nullptr;
	double (*value)(void* ctx, uint32_t i) = nullptr;
	double (*minValue)(void* ctx, uint32_t i) = nullptr;
	double (*maxValue)(void* ctx, uint32_t i) = nullptr;
	void (*setValue)(void* ctx, uint32_t i, double real) = nullptr;
	void (*editBegin)(void* ctx, uint32_t i) = nullptr; // optional
	void (*editEnd)(void* ctx, uint32_t i) = nullptr;	// optional
	// Optional analysis displays (all may be null):
	// spectrumBands fills outDb with log-band levels in dB (48 bands,
	// 20 Hz..20 kHz) and returns the band count.
	int (*spectrumBands)(void* ctx, float* outDb, int maxBands) = nullptr;
	// levels returns display peak/RMS (linear) for L/R meters.
	void (*levels)(void* ctx, float* peakL, float* peakR, float* rmsL,
				   float* rmsR) = nullptr;
	// overlay draws custom content (e.g. an EQ response curve) over the
	// spectrum area; use AeSpectrumRect() for its geometry.
	void (*overlay)(void* ctx, AeEditorCanvas& c, int w, int h) = nullptr;
	void* ctx = nullptr;
};

// Spectrum area geometry shared by PaintAeEditor and overlay callbacks.
inline void AeSpectrumRect(int w, int h, bool hasLevels, float& x0, float& y0,
						   float& x1, float& y1) {
	x0 = 14.0f;
	y0 = static_cast<float>(h) * 0.60f;
	x1 = static_cast<float>(w) - (hasLevels ? 78.0f : 14.0f);
	y1 = static_cast<float>(h) - 12.0f;
}

inline double AeNormOf(const AeEditorParams& p, uint32_t i) {
	if (!p.value || !p.minValue || !p.maxValue) return 0.5;
	const double mn = p.minValue(p.ctx, i);
	const double mx = p.maxValue(p.ctx, i);
	if (mx <= mn) return 0.5;
	const double n = (p.value(p.ctx, i) - mn) / (mx - mn);
	return n < 0.0 ? 0.0 : (n > 1.0 ? 1.0 : n);
}

inline int AeEditorHitTest(const std::vector<AeKnobHit>& hits, float x,
						   float y) {
	for (std::size_t i = 0; i < hits.size(); ++i) {
		const float dx = x - hits[i].cx;
		const float dy = y - hits[i].cy;
		const float rr = hits[i].r + 6.0f;
		if (dx * dx + dy * dy <= rr * rr) return static_cast<int>(i);
	}
	return -1;
}

// Default scaffold UI: dark panel, title, one knob per parameter (drag
// vertically or use the mouse wheel). Replace this body with custom
// drawing (curves, meters, artwork) for a real plugin interface.
inline void PaintAeEditor(AeEditorCanvas& c, int w, int h, const char* title,
						  const AeEditorParams& p,
						  std::vector<AeKnobHit>* hits) {
	c.Clear();
	if (hits) hits->clear();
	const AeColor bg{26, 26, 30, 255};
	const AeColor grid{42, 42, 50, 255};
	const AeColor knobBody{52, 52, 62, 255};
	const AeColor knobRing{120, 120, 135, 255};
	const AeColor accent{255, 176, 66, 255};
	const AeColor label{205, 205, 212, 255};
	const AeColor value{150, 150, 162, 255};

	c.FillRect(0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h), bg);
	for (int x = 48; x < w; x += 48)
		c.DrawLine(static_cast<float>(x), 0.0f, static_cast<float>(x),
				   static_cast<float>(h), grid, 1.0f);
	for (int y = 48; y < h; y += 48)
		c.DrawLine(0.0f, static_cast<float>(y), static_cast<float>(w),
				   static_cast<float>(y), grid, 1.0f);
	c.DrawText(14.0f, 24.0f, title ? title : "", 15.0f, label);

	// Optional spectrum analyzer (bottom strip) + overlay (EQ curve) +
	// peak/RMS meters (right strip). Knobs use the remaining area.
	const bool hasSpectrum = p.spectrumBands != nullptr;
	const bool hasLevels = p.levels != nullptr;
	float specX0 = 0.0f, specY0 = 0.0f, specX1 = 0.0f, specY1 = 0.0f;
	if (hasSpectrum) {
		AeSpectrumRect(w, h, hasLevels, specX0, specY0, specX1, specY1);
		float bandDb[64];
		int bands = p.spectrumBands(p.ctx, bandDb, 64);
		if (bands > 64) bands = 64;
		if (bands > 0) {
			const AeColor specFill{38, 46, 58, 255};
			const AeColor specLine{96, 150, 210, 255};
			std::vector<AePt> fill;
			std::vector<AePt> top;
			fill.push_back(AePt{specX0, specY1});
			for (int i = 0; i < bands; ++i) {
				const float t = static_cast<float>(i) /
								static_cast<float>(bands > 1 ? bands - 1 : 1);
				float norm = (bandDb[i] + 60.0f) / 60.0f; // -60..0 dB
				if (norm < 0.0f) norm = 0.0f;
				if (norm > 1.0f) norm = 1.0f;
				const float x = specX0 + (specX1 - specX0) * t;
				const float y = specY1 - norm * (specY1 - specY0);
				fill.push_back(AePt{x, y});
				top.push_back(AePt{x, y});
			}
			fill.push_back(AePt{specX1, specY1});
			c.FillPath(fill, specFill);
			c.StrokePath(top, specLine, 1.5f, false);
		}
		c.DrawLine(specX0, specY1, specX1, specY1, grid, 1.0f);
	}
	if (p.overlay) p.overlay(p.ctx, c, w, h);
	if (hasLevels) {
		float peakL = 0.0f, peakR = 0.0f, rmsL = 0.0f, rmsR = 0.0f;
		p.levels(p.ctx, &peakL, &peakR, &rmsL, &rmsR);
		const AeColor meterTrack{36, 36, 42, 255};
		const AeColor meterPeak{255, 176, 66, 255};
		const AeColor meterRms{84, 190, 110, 255};
		const float meterTop = 48.0f;
		const float meterBottom = static_cast<float>(h) - 24.0f;
		const float meterH = meterBottom - meterTop;
		auto drawMeter = [&](float x, float peak, float rms) {
			c.FillRect(x, meterTop, 14.0f, meterH, meterTrack);
			auto frac = [](float linear) {
				float db = linear > 1.0e-4f
							   ? 20.0f * std::log10(linear)
							   : -60.0f;
				if (db < -60.0f) db = -60.0f;
				if (db > 0.0f) db = 0.0f;
				return (db + 60.0f) / 60.0f;
			};
			const float peakFrac = frac(peak);
			const float rmsFrac = frac(rms);
			if (rmsFrac > 0.0f)
				c.FillRect(x, meterBottom - rmsFrac * meterH, 14.0f,
						   rmsFrac * meterH, meterRms);
			if (peakFrac > 0.0f)
				c.FillRect(x, meterBottom - peakFrac * meterH, 14.0f, 2.0f,
						   meterPeak);
		};
		drawMeter(static_cast<float>(w) - 64.0f, peakL, rmsL);
		drawMeter(static_cast<float>(w) - 40.0f, peakR, rmsR);
		c.DrawText(static_cast<float>(w) - 60.0f,
				   static_cast<float>(h) - 8.0f, "L", 11.0f, value);
		c.DrawText(static_cast<float>(w) - 36.0f,
				   static_cast<float>(h) - 8.0f, "R", 11.0f, value);
	}

	if (p.count == 0 || !p.name || !p.value) {
		c.DrawText(14.0f, 52.0f, "No parameters", 13.0f, value);
		return;
	}
	const uint32_t cols = p.count <= 2 ? p.count : (p.count <= 6 ? 3 : 4);
	const uint32_t rows = (p.count + cols - 1) / cols;
	const float availW =
		static_cast<float>(w) - 48.0f - (hasLevels ? 64.0f : 0.0f);
	const float knobBottom =
		hasSpectrum ? specY0 - 12.0f : static_cast<float>(h) - 8.0f;
	const float availH = knobBottom - 56.0f;
	const float cellW = availW / static_cast<float>(cols);
	const float cellH = availH / static_cast<float>(rows);
	float r = (cellW < cellH ? cellW : cellH) * 0.30f;
	if (r < 12.0f) r = 12.0f;
	if (r > 42.0f) r = 42.0f;

	for (uint32_t i = 0; i < p.count; ++i) {
		const uint32_t col = i % cols;
		const uint32_t row = i / cols;
		const float cx = 24.0f + cellW * (static_cast<float>(col) + 0.5f);
		const float cy = 56.0f + cellH * (static_cast<float>(row) + 0.40f);
		if (hits) hits->push_back(AeKnobHit{cx, cy, r, i});

		// Ring as a stroked circle path (demonstrates StrokePath).
		std::vector<AePt> ring;
		for (int s = 0; s < 36; ++s) {
			const float a = static_cast<float>(s) * 6.2831853f / 36.0f;
			ring.push_back(AePt{cx + (r + 3.0f) * std::cos(a),
								cy + (r + 3.0f) * std::sin(a)});
		}
		c.StrokePath(ring, knobRing, 2.0f, true);
		c.FillCircle(cx, cy, r, knobBody);

		const double norm = AeNormOf(p, i);
		const float theta =
			static_cast<float>(2.3561945 + norm * 4.712389); // 135deg..405deg
		c.DrawLine(cx, cy, cx + r * 0.72f * std::cos(theta),
				   cy + r * 0.72f * std::sin(theta), accent, 3.0f);

		const char* nm = p.name(p.ctx, i);
		const std::string labelText = nm ? nm : "";
		const float labelW = static_cast<float>(labelText.size()) * 7.2f;
		c.DrawText(cx - labelW * 0.5f, cy + r + 18.0f, labelText, 12.0f,
				   label);
		if (p.value) {
			char buf[64];
			std::snprintf(buf, sizeof(buf), "%.2f", p.value(p.ctx, i));
			const float valueW = static_cast<float>(std::strlen(buf)) * 6.6f;
			c.DrawText(cx - valueW * 0.5f, cy + r + 34.0f, buf, 11.0f, value);
		}
	}
}

// Feed rendered output into the spectrum analyzer (mono mixdown) and the
// level meter. Audio-thread safe: ring-buffer writes + atomic accumulators
// only, no allocation. Called by the CLAP/VST3 glue after ProcessBlock.
inline void AeFeedAnalysis(ae::dsp::SpectrumAnalyzer& analyzer,
						   ae::dsp::LevelMeter& meter, float* const* outs,
						   uint32_t numCh, uint32_t frames) noexcept {
	if (!outs || numCh == 0 || frames == 0) return;
	meter.PushStereo(outs[0], numCh > 1 ? outs[1] : nullptr,
					 static_cast<int>(frames));
	float mono[512];
	for (uint32_t off = 0; off < frames; off += 512) {
		const uint32_t n = frames - off < 512 ? frames - off : 512;
		for (uint32_t i = 0; i < n; ++i)
			mono[i] = numCh > 1 ? 0.5f * (outs[0][off + i] + outs[1][off + i])
								: outs[0][off + i];
		analyzer.Push(mono, static_cast<int>(n));
	}
}

// Draw a magnitude-response curve (respDb per log-spaced point, 20 Hz..
// 20 kHz) over the spectrum area: filled area + accent stroke + 0 dB line.
// Used by examples that define AE_EX_DRAWS_RESPONSE.
inline void AeDrawResponseOverlay(AeEditorCanvas& c, int w, int h,
								  bool hasLevels, const float* respDb,
								  int points) {
	if (!respDb || points < 2) return;
	float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
	AeSpectrumRect(w, h, hasLevels, x0, y0, x1, y1);
	const float zeroY = y0 + (y1 - y0) * 0.55f;
	c.DrawLine(x0, zeroY, x1, zeroY, AeColor{70, 70, 82, 255}, 1.0f);
	std::vector<AePt> fill;
	std::vector<AePt> top;
	fill.push_back(AePt{x0, y1});
	for (int i = 0; i < points; ++i) {
		const float t = static_cast<float>(i) / static_cast<float>(points - 1);
		float db = respDb[i];
		if (db < -24.0f) db = -24.0f;
		if (db > 24.0f) db = 24.0f;
		const float x = x0 + (x1 - x0) * t;
		const float y = zeroY - (db / 24.0f) * (y1 - y0) * 0.5f;
		fill.push_back(AePt{x, y});
		top.push_back(AePt{x, y});
	}
	fill.push_back(AePt{x1, y1});
	c.FillPath(fill, AeColor{54, 44, 30, 255});
	c.StrokePath(top, AeColor{255, 176, 66, 255}, 2.0f, false);
}

struct AeEditorState {
#if defined(_WIN32)
	HWND hwnd = nullptr;
	HDC memDC = nullptr;
	HBITMAP memBitmap = nullptr;
	int memW = 0;
	int memH = 0;
#endif
	int width = 640;
	int height = 360;
	double scale = 1.0;
	const char* title = "";
	AeEditorParams params;
	AeEditorCanvas canvas;
	std::vector<AeKnobHit> hits;
	int dragParam = -1;
	int dragStartY = 0;
	double dragStartNorm = 0.0;
};

#if defined(_WIN32)
inline COLORREF AeToColorRef(AeColor c) {
	return RGB(c.r, c.g, c.b);
}

inline void AeEditorReplayGdi(HDC dc, const AeEditorCanvas& canvas) {
	for (const AeDrawCmd& cmd : canvas.cmds) {
		if (cmd.color.a == 0) continue;
		switch (cmd.kind) {
		case AeCmdKind::Rect: {
			HBRUSH brush = CreateSolidBrush(AeToColorRef(cmd.color));
			RECT rc{static_cast<int>(cmd.x0), static_cast<int>(cmd.y0),
					static_cast<int>(cmd.x0 + cmd.x1),
					static_cast<int>(cmd.y0 + cmd.y1)};
			FillRect(dc, &rc, brush);
			DeleteObject(brush);
			break;
		}
		case AeCmdKind::Circle: {
			HBRUSH brush = CreateSolidBrush(AeToColorRef(cmd.color));
			HGDIOBJ oldBrush = SelectObject(dc, brush);
			HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
			Ellipse(dc, static_cast<int>(cmd.x0 - cmd.x1),
					static_cast<int>(cmd.y0 - cmd.x1),
					static_cast<int>(cmd.x0 + cmd.x1),
					static_cast<int>(cmd.y0 + cmd.x1));
			SelectObject(dc, oldPen);
			SelectObject(dc, oldBrush);
			DeleteObject(brush);
			break;
		}
		case AeCmdKind::Line: {
			HPEN pen = CreatePen(PS_SOLID,
								 static_cast<int>(cmd.strokeWidth + 0.5f),
								 AeToColorRef(cmd.color));
			HGDIOBJ oldPen = SelectObject(dc, pen);
			MoveToEx(dc, static_cast<int>(cmd.x0), static_cast<int>(cmd.y0),
					 nullptr);
			LineTo(dc, static_cast<int>(cmd.x1), static_cast<int>(cmd.y1));
			SelectObject(dc, oldPen);
			DeleteObject(pen);
			break;
		}
		case AeCmdKind::Path: {
			if (cmd.points.size() < 2) break;
			std::vector<POINT> pts;
			pts.reserve(cmd.points.size());
			for (const AePt& pt : cmd.points)
				pts.push_back(POINT{static_cast<int>(pt.x + 0.5f),
									static_cast<int>(pt.y + 0.5f)});
			if (cmd.filled) {
				HBRUSH brush = CreateSolidBrush(AeToColorRef(cmd.color));
				HGDIOBJ oldBrush = SelectObject(dc, brush);
				HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
				Polygon(dc, pts.data(), static_cast<int>(pts.size()));
				SelectObject(dc, oldPen);
				SelectObject(dc, oldBrush);
				DeleteObject(brush);
			} else {
				HPEN pen = CreatePen(PS_SOLID,
									 static_cast<int>(cmd.strokeWidth + 0.5f),
									 AeToColorRef(cmd.color));
				HGDIOBJ oldPen = SelectObject(dc, pen);
				Polyline(dc, pts.data(), static_cast<int>(pts.size()));
				if (cmd.closed && pts.size() > 2) {
					MoveToEx(dc, pts.back().x, pts.back().y, nullptr);
					LineTo(dc, pts.front().x, pts.front().y);
				}
				SelectObject(dc, oldPen);
				DeleteObject(pen);
			}
			break;
		}
		case AeCmdKind::Text: {
			if (cmd.text.empty()) break;
			const int oldMode = SetBkMode(dc, TRANSPARENT);
			const COLORREF oldColor = SetTextColor(dc, AeToColorRef(cmd.color));
			HFONT font = CreateFontA(
				-static_cast<int>(cmd.fontSize + 0.5f), 0, 0, 0, FW_NORMAL,
				FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
				CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
				DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
			HGDIOBJ oldFont = font ? SelectObject(dc, font) : nullptr;
			TextOutA(dc, static_cast<int>(cmd.x0), static_cast<int>(cmd.y0),
					 cmd.text.c_str(), static_cast<int>(cmd.text.size()));
			if (font) {
				SelectObject(dc, oldFont);
				DeleteObject(font);
			}
			SetTextColor(dc, oldColor);
			SetBkMode(dc, oldMode);
			break;
		}
		}
	}
}

inline LRESULT CALLBACK AeEditorWndProc(HWND hwnd, UINT msg, WPARAM wParam,
										LPARAM lParam) {
	AeEditorState* st = nullptr;
	if (msg == WM_NCCREATE) {
		auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
		st = static_cast<AeEditorState*>(cs->lpCreateParams);
		SetWindowLongPtrW(hwnd, GWLP_USERDATA,
						  reinterpret_cast<LONG_PTR>(st));
		if (st) st->hwnd = hwnd;
	} else {
		st = reinterpret_cast<AeEditorState*>(
			GetWindowLongPtrW(hwnd, GWLP_USERDATA));
	}
	if (!st) return DefWindowProcW(hwnd, msg, wParam, lParam);

	switch (msg) {
	case WM_ERASEBKGND:
		return 1; // we paint the full client area (double-buffered)
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hwnd, &ps);
		RECT rc{};
		GetClientRect(hwnd, &rc);
		const int w = rc.right - rc.left;
		const int h = rc.bottom - rc.top;
		if (w > 0 && h > 0) {
			if (!st->memDC) st->memDC = CreateCompatibleDC(hdc);
			if (st->memDC && (st->memW != w || st->memH != h)) {
				if (st->memBitmap) DeleteObject(st->memBitmap);
				st->memBitmap = CreateCompatibleBitmap(hdc, w, h);
				st->memW = w;
				st->memH = h;
			}
			if (st->memDC && st->memBitmap) {
				HGDIOBJ oldBmp = SelectObject(st->memDC, st->memBitmap);
				PaintAeEditor(st->canvas, w, h, st->title, st->params,
							  &st->hits);
				AeEditorReplayGdi(st->memDC, st->canvas);
				BitBlt(hdc, 0, 0, w, h, st->memDC, 0, 0, SRCCOPY);
				SelectObject(st->memDC, oldBmp);
			}
		}
		EndPaint(hwnd, &ps);
		return 0;
	}
	case WM_SIZE:
		st->width = LOWORD(lParam);
		st->height = HIWORD(lParam);
		return 0;
	case WM_LBUTTONDOWN: {
		const float x = static_cast<float>(LOWORD(lParam));
		const float y = static_cast<float>(HIWORD(lParam));
		const int hit = AeEditorHitTest(st->hits, x, y);
		if (hit >= 0) {
			st->dragParam = static_cast<int>(st->hits[hit].param);
			st->dragStartY = static_cast<int>(y);
			st->dragStartNorm = AeNormOf(st->params,
										 static_cast<uint32_t>(st->dragParam));
			if (st->params.editBegin)
				st->params.editBegin(st->params.ctx,
									 static_cast<uint32_t>(st->dragParam));
			SetCapture(hwnd);
		}
		return 0;
	}
	case WM_MOUSEMOVE: {
		if (st->dragParam >= 0 && st->params.setValue && st->params.minValue &&
			st->params.maxValue) {
			const uint32_t i = static_cast<uint32_t>(st->dragParam);
			double norm = st->dragStartNorm +
						  static_cast<double>(st->dragStartY -
											  static_cast<int>(HIWORD(lParam))) /
							  150.0;
			if (norm < 0.0) norm = 0.0;
			if (norm > 1.0) norm = 1.0;
			const double mn = st->params.minValue(st->params.ctx, i);
			const double mx = st->params.maxValue(st->params.ctx, i);
			st->params.setValue(st->params.ctx, i, mn + norm * (mx - mn));
			InvalidateRect(hwnd, nullptr, FALSE);
		}
		return 0;
	}
	case WM_LBUTTONUP: {
		if (st->dragParam >= 0) {
			if (st->params.editEnd)
				st->params.editEnd(st->params.ctx,
								   static_cast<uint32_t>(st->dragParam));
			st->dragParam = -1;
			ReleaseCapture();
		}
		return 0;
	}
	case WM_MOUSEWHEEL: {
		const float x = static_cast<float>(LOWORD(lParam));
		const float y = static_cast<float>(HIWORD(lParam));
		const int hit = AeEditorHitTest(st->hits, x, y);
		if (hit >= 0 && st->params.setValue && st->params.minValue &&
			st->params.maxValue) {
			const uint32_t i = st->hits[hit].param;
			if (st->params.editBegin) st->params.editBegin(st->params.ctx, i);
			double norm = AeNormOf(st->params, i) +
						  static_cast<double>(GET_WHEEL_DELTA_WPARAM(wParam)) /
							  120.0 * 0.04;
			if (norm < 0.0) norm = 0.0;
			if (norm > 1.0) norm = 1.0;
			const double mn = st->params.minValue(st->params.ctx, i);
			const double mx = st->params.maxValue(st->params.ctx, i);
			st->params.setValue(st->params.ctx, i, mn + norm * (mx - mn));
			if (st->params.editEnd) st->params.editEnd(st->params.ctx, i);
			InvalidateRect(hwnd, nullptr, FALSE);
			return 0;
		}
		return DefWindowProcW(hwnd, msg, wParam, lParam);
	}
	case WM_DESTROY:
		st->hwnd = nullptr;
		return 0;
	default:
		return DefWindowProcW(hwnd, msg, wParam, lParam);
	}
}

inline bool AeEditorEnsureClass() {
	static bool registered = false;
	if (registered) return true;
	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
	wc.lpfnWndProc = &AeEditorWndProc;
	wc.hInstance = GetModuleHandleW(nullptr);
	wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); // IDC_ARROW
	wc.lpszClassName = L"AeExampleEditor";
	registered = RegisterClassExW(&wc) != 0 ||
				 GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
	return registered;
}

inline bool AeEditorCreateWindow(AeEditorState& st, HWND parent) {
	if (st.hwnd) return true;
	if (!AeEditorEnsureClass()) return false;
	const DWORD style =
		parent ? (WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS) : WS_POPUP;
	st.hwnd = CreateWindowExW(0, L"AeExampleEditor", L"", style, 0, 0,
							  st.width, st.height, parent, nullptr,
							  GetModuleHandleW(nullptr), &st);
	return st.hwnd != nullptr;
}

inline void AeEditorDestroyWindow(AeEditorState& st) {
	if (st.hwnd) {
		DestroyWindow(st.hwnd);
		st.hwnd = nullptr;
	}
	if (st.memBitmap) {
		DeleteObject(st.memBitmap);
		st.memBitmap = nullptr;
	}
	if (st.memDC) {
		DeleteDC(st.memDC);
		st.memDC = nullptr;
	}
	st.memW = 0;
	st.memH = 0;
}

inline void AeEditorResize(AeEditorState& st, int w, int h) {
	st.width = w;
	st.height = h;
	if (st.hwnd)
		SetWindowPos(st.hwnd, nullptr, 0, 0, w, h,
					 SWP_NOZORDER | SWP_NOMOVE);
}

inline void AeEditorFitToParent(AeEditorState& st) {
	if (!st.hwnd) return;
	HWND parent = GetParent(st.hwnd);
	if (!parent) return;
	RECT rc{};
	GetClientRect(parent, &rc);
	AeEditorResize(st, rc.right - rc.left, rc.bottom - rc.top);
	SetWindowPos(st.hwnd, nullptr, 0, 0, 0, 0,
				 SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE);
}
#else
// Non-Windows: no window yet (NSView/X11 glue TODO - see AGENTS.md).
inline bool AeEditorCreateWindow(AeEditorState&, void*) {
	return false;
}
inline void AeEditorDestroyWindow(AeEditorState&) {}
inline void AeEditorResize(AeEditorState& st, int w, int h) {
	st.width = w;
	st.height = h;
}
inline void AeEditorFitToParent(AeEditorState&) {}
#endif

} // namespace ae::examples::detail

#endif // AE_EX_HAS_EDITOR

#if defined(AE_FORMAT_CLAP)
// ---------------------------------------------------------------------------
// CLAP entry point
// ---------------------------------------------------------------------------

#include <clap/clap.h>
#include <clap/entry.h>
#include <clap/ext/audio-ports.h>
#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
#include <clap/ext/gui.h>
#endif
#include <clap/ext/note-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <clap/factory/plugin-factory.h>

namespace {

const char* const kFeatures[] = {AE_EX_CLAP_FEATURES, nullptr};

const clap_plugin_descriptor_t kDescriptor = {
	CLAP_VERSION,
	AE_EX_CLAP_ID,
	AE_EX_NAME,
	AE_EX_VENDOR,
	AE_EX_URL,
	"", // manual_url
	"", // support_url
	AE_EX_VERSION,
	AE_EX_DESCRIPTION,
	kFeatures,
};

struct Instance {
	AE_EX_PROCESSOR_TYPE processor;
	const clap_host_t* host = nullptr;
#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
	ae::examples::detail::AeEditorState* editor = nullptr;
	std::vector<uint8_t> changed; // params edited from the GUI (flush events)
	ae::dsp::SpectrumAnalyzer analyzer; // fed from PluginProcess (audio thread)
	ae::dsp::LevelMeter meter;
	Instance() : changed(processor.NumParameters(), 0) {}
#endif
};

Instance* GetInstance(const clap_plugin_t* plugin) {
	return static_cast<Instance*>(plugin->plugin_data);
}

bool PluginInit(const clap_plugin_t*) { return true; }

void PluginDestroy(const clap_plugin_t* plugin) {
	Instance* inst = GetInstance(plugin);
#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
	if (inst->editor) {
		ae::examples::detail::AeEditorDestroyWindow(*inst->editor);
		delete inst->editor;
	}
#endif
	delete inst;
	delete plugin;
}

bool PluginActivate(const clap_plugin_t* plugin, double sampleRate, uint32_t,
					uint32_t maxFrames) {
	ae::ProcessSpec spec;
	spec.sampleRate = static_cast<ae::u32>(sampleRate);
	spec.numChannels = static_cast<ae::u32>(ae::examples::detail::kChannels);
	spec.maxBlockSize = maxFrames;
	Instance* inst = GetInstance(plugin);
	inst->processor.Prepare(spec);
#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
	inst->analyzer.Init(2048, sampleRate);
	inst->meter.Reset();
#endif
	return true;
}
void PluginDeactivate(const clap_plugin_t*) {}
bool PluginStartProcessing(const clap_plugin_t*) { return true; }
void PluginStopProcessing(const clap_plugin_t*) {}
void PluginReset(const clap_plugin_t* plugin) { GetInstance(plugin)->processor.Reset(); }

void ApplyEvents(Instance* inst, const clap_input_events_t* in) {
	if (!in) return;
	const uint32_t count = in->size(in);
	for (uint32_t i = 0; i < count; ++i) {
		const clap_event_header_t* hdr = in->get(in, i);
		if (!hdr) continue;
		if (hdr->type == CLAP_EVENT_PARAM_VALUE) {
			const auto* ev = reinterpret_cast<const clap_event_param_value_t*>(hdr);
			const auto& params = inst->processor.Parameters();
			if (ev->param_id >= 1 && ev->param_id <= params.size()) {
				const auto& p = params[ev->param_id - 1];
				inst->processor.SetParameter(static_cast<ae::i32>(ev->param_id - 1),
											 static_cast<float>(p.ToNormalized(
												 static_cast<float>(ev->value))));
			}
		} else if (hdr->type == CLAP_EVENT_NOTE_ON) {
			const auto* ev = reinterpret_cast<const clap_event_note_t*>(hdr);
			inst->processor.NoteOn(ev->key, static_cast<float>(ev->velocity));
		} else if (hdr->type == CLAP_EVENT_NOTE_OFF) {
			const auto* ev = reinterpret_cast<const clap_event_note_t*>(hdr);
			inst->processor.NoteOff(ev->key);
		}
	}
}

clap_process_status PluginProcess(const clap_plugin_t* plugin,
								  const clap_process_t* process) {
	Instance* inst = GetInstance(plugin);
	ApplyEvents(inst, process->in_events);

	const float* inPtrs[ae::examples::detail::kMaxChannels] = {};
	float* outPtrs[ae::examples::detail::kMaxChannels] = {};
	uint32_t numOutCh = 0;
	for (uint32_t p = 0; p < process->audio_outputs_count; ++p) {
		clap_audio_buffer_t* out = &process->audio_outputs[p];
		if (!out->data32) return CLAP_PROCESS_ERROR; // examples are 32-bit only
		numOutCh = out->channel_count < ae::examples::detail::kMaxChannels
					   ? out->channel_count
					   : ae::examples::detail::kMaxChannels;
		for (uint32_t ch = 0; ch < numOutCh; ++ch) outPtrs[ch] = out->data32[ch];
	}
	if (AE_EX_NUM_INPUTS > 0 && process->audio_inputs_count > 0) {
		const clap_audio_buffer_t* in = &process->audio_inputs[0];
		if (in->data32) {
			const uint32_t n = in->channel_count < ae::examples::detail::kMaxChannels
								   ? in->channel_count
								   : ae::examples::detail::kMaxChannels;
			for (uint32_t ch = 0; ch < n; ++ch) inPtrs[ch] = in->data32[ch];
		}
	}
	const float* const* inputs =
		(AE_EX_NUM_INPUTS > 0) ? static_cast<const float* const*>(inPtrs) : nullptr;
	inst->processor.ProcessBlock(inputs, outPtrs, numOutCh, process->frames_count);
#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
	ae::examples::detail::AeFeedAnalysis(inst->analyzer, inst->meter, outPtrs,
										 numOutCh, process->frames_count);
#endif
	return CLAP_PROCESS_CONTINUE;
}

// --- clap.audio-ports -------------------------------------------------------

uint32_t PortsCount(const clap_plugin_t*, bool is_input) {
	return (is_input ? AE_EX_NUM_INPUTS : AE_EX_NUM_OUTPUTS) > 0 ? 1 : 0;
}

bool PortsGet(const clap_plugin_t*, uint32_t index, bool is_input,
			  clap_audio_port_info_t* info) {
	if (index != 0) return false;
	const uint32_t channels =
		static_cast<uint32_t>(is_input ? AE_EX_NUM_INPUTS : AE_EX_NUM_OUTPUTS);
	if (channels == 0) return false;
	info->id = 0;
	std::snprintf(info->name, sizeof(info->name), "%s", is_input ? "Input" : "Output");
	info->flags = CLAP_AUDIO_PORT_IS_MAIN;
	info->channel_count = channels;
	info->port_type = channels == 1 ? CLAP_PORT_MONO : (channels == 2 ? CLAP_PORT_STEREO : "");
	info->in_place_pair = 0;
	return true;
}

const clap_plugin_audio_ports_t kAudioPorts = {PortsCount, PortsGet};

// --- clap.params ------------------------------------------------------------

uint32_t ParamsCount(const clap_plugin_t* plugin) {
	return static_cast<uint32_t>(GetInstance(plugin)->processor.NumParameters());
}

bool ParamsGetInfo(const clap_plugin_t* plugin, uint32_t param_index,
				   clap_param_info_t* info) {
	const auto& params = GetInstance(plugin)->processor.Parameters();
	if (param_index >= params.size()) return false;
	const auto& p = params[param_index];
	info->id = param_index + 1;
	info->flags = CLAP_PARAM_IS_AUTOMATABLE;
	info->cookie = nullptr;
	const ae::String& disp = p.label.Empty() ? p.name : p.label;
	std::snprintf(info->name, sizeof(info->name), "%s", disp.Std().c_str());
	info->module[0] = '\0';
	info->min_value = p.minValue;
	info->max_value = p.maxValue;
	info->default_value = p.ToReal(p.defaultValue);
	return true;
}

bool ParamsGetValue(const clap_plugin_t* plugin, clap_id param_id, double* out_value) {
	Instance* inst = GetInstance(plugin);
	const auto& params = inst->processor.Parameters();
	if (param_id < 1 || param_id > static_cast<clap_id>(params.size())) return false;
	const auto& p = params[param_id - 1];
	*out_value = p.ToReal(inst->processor.GetParameter(param_id - 1));
	return true;
}

bool ParamsValueToText(const clap_plugin_t* plugin, clap_id param_id, double value,
					   char* out_buffer, uint32_t out_buffer_capacity) {
	const auto& params = GetInstance(plugin)->processor.Parameters();
	if (param_id < 1 || param_id > static_cast<clap_id>(params.size())) return false;
	const auto& p = params[param_id - 1];
	if (!p.unit.Empty())
		std::snprintf(out_buffer, out_buffer_capacity, "%.3f %s", value,
					  p.unit.Std().c_str());
	else
		std::snprintf(out_buffer, out_buffer_capacity, "%.3f", value);
	return true;
}

bool ParamsTextToValue(const clap_plugin_t* plugin, clap_id param_id,
					   const char* param_value_text, double* out_value) {
	const auto& params = GetInstance(plugin)->processor.Parameters();
	if (param_id < 1 || param_id > static_cast<clap_id>(params.size())) return false;
	char* end = nullptr;
	const double v = std::strtod(param_value_text, &end);
	if (end == param_value_text) return false;
	const auto& p = params[param_id - 1];
	*out_value = p.ToNormalized(static_cast<float>(v));
	return true;
}

void ParamsFlush(const clap_plugin_t* plugin, const clap_input_events_t* in,
				 const clap_output_events_t* out) {
	Instance* inst = GetInstance(plugin);
	ApplyEvents(inst, in);
	(void)out; // used only by the editor block below
#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
	// Report GUI edits to the host as live param-value events.
	if (out) {
		const auto& params = inst->processor.Parameters();
		for (uint32_t i = 0; i < inst->changed.size() && i < params.size(); ++i) {
			if (!inst->changed[i]) continue;
			clap_event_param_value_t ev{};
			ev.header.type = CLAP_EVENT_PARAM_VALUE;
			ev.header.flags = CLAP_EVENT_IS_LIVE;
			ev.header.size = sizeof(ev);
			ev.param_id = i + 1;
			ev.cookie = nullptr;
			ev.value = params[i].ToReal(
				inst->processor.GetParameter(static_cast<ae::i32>(i)));
			out->try_push(out, &ev.header);
			inst->changed[i] = 0;
		}
	}
#endif
}

const clap_plugin_params_t kParamsExt = {ParamsCount, ParamsGetInfo, ParamsGetValue,
										 ParamsValueToText, ParamsTextToValue, ParamsFlush};

// --- clap.state -------------------------------------------------------------
// Session recall blob: one normalized double per parameter.

bool WriteAll(const clap_ostream_t* stream, const void* data, uint64_t size) {
	const auto* bytes = static_cast<const uint8_t*>(data);
	uint64_t done = 0;
	while (done < size) {
		const int64_t n = stream->write(stream, bytes + done, size - done);
		if (n <= 0) return false;
		done += static_cast<uint64_t>(n);
	}
	return true;
}

bool ReadAll(const clap_istream_t* stream, void* data, uint64_t size) {
	auto* bytes = static_cast<uint8_t*>(data);
	uint64_t done = 0;
	while (done < size) {
		const int64_t n = stream->read(stream, bytes + done, size - done);
		if (n <= 0) return false;
		done += static_cast<uint64_t>(n);
	}
	return true;
}

bool StateSave(const clap_plugin_t* plugin, const clap_ostream_t* stream) {
	Instance* inst = GetInstance(plugin);
	const uint32_t count = static_cast<uint32_t>(inst->processor.NumParameters());
	for (uint32_t i = 0; i < count; ++i) {
		const double v = inst->processor.GetParameter(static_cast<ae::i32>(i));
		if (!WriteAll(stream, &v, sizeof(v))) return false;
	}
	return true;
}

bool StateLoad(const clap_plugin_t* plugin, const clap_istream_t* stream) {
	Instance* inst = GetInstance(plugin);
	const auto& params = inst->processor.Parameters();
	for (uint32_t i = 0; i < params.size(); ++i) {
		double v = params[i].defaultValue;
		if (!ReadAll(stream, &v, sizeof(v))) return false;
		inst->processor.SetParameter(static_cast<ae::i32>(i), static_cast<float>(v));
	}
	return true;
}

const clap_plugin_state_t kStateExt = {StateSave, StateLoad};

// --- clap.note-ports --------------------------------------------------------

uint32_t NotePortsCount(const clap_plugin_t*, bool is_input) {
	return (is_input && AE_EX_IS_SYNTH) ? 1 : 0;
}

bool NotePortsGet(const clap_plugin_t*, uint32_t index, bool is_input,
				  clap_note_port_info_t* info) {
	if (index != 0 || !is_input) return false;
	info->id = 0;
	std::snprintf(info->name, sizeof(info->name), "%s", "Note In");
	info->supported_dialects = CLAP_NOTE_DIALECT_CLAP;
	info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
	return true;
}

const clap_plugin_note_ports_t kNotePortsExt = {NotePortsCount, NotePortsGet};

#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
// --- clap.gui (editor scaffold; Windows embedded window, stub elsewhere) ---

const char* EdName(void* ctx, uint32_t i) {
	// ae::String::Std() returns a temporary; park it in a thread-local
	// buffer (the paint code copies the string immediately).
	static thread_local std::string buf;
	const auto& p = static_cast<Instance*>(ctx)->processor.Parameters()[i];
	buf = (p.label.Empty() ? p.name : p.label).Std();
	return buf.c_str();
}
double EdValue(void* ctx, uint32_t i) {
	Instance* inst = static_cast<Instance*>(ctx);
	return inst->processor.Parameters()[i].ToReal(
		inst->processor.GetParameter(static_cast<ae::i32>(i)));
}
double EdMin(void* ctx, uint32_t i) {
	return static_cast<Instance*>(ctx)->processor.Parameters()[i].minValue;
}
double EdMax(void* ctx, uint32_t i) {
	return static_cast<Instance*>(ctx)->processor.Parameters()[i].maxValue;
}
void EdSetValue(void* ctx, uint32_t i, double real) {
	Instance* inst = static_cast<Instance*>(ctx);
	const auto& p = inst->processor.Parameters()[i];
	inst->processor.SetParameter(static_cast<ae::i32>(i),
								 p.ToNormalized(static_cast<float>(real)));
	if (i < inst->changed.size()) inst->changed[i] = 1;
	if (inst->host && inst->host->get_extension) {
		if (const auto* hp = static_cast<const clap_host_params_t*>(
				inst->host->get_extension(inst->host, CLAP_EXT_PARAMS)))
			hp->request_flush(inst->host);
	}
}
int EdSpectrum(void* ctx, float* outDb, int maxBands) {
	Instance* inst = static_cast<Instance*>(ctx);
	inst->analyzer.Process();
	const int bands = maxBands < 48 ? maxBands : 48;
	for (int i = 0; i < bands; ++i)
		outDb[i] = inst->analyzer.BandLevelDb(i, bands);
	return bands;
}
void EdLevels(void* ctx, float* peakL, float* peakR, float* rmsL,
			  float* rmsR) {
	Instance* inst = static_cast<Instance*>(ctx);
	inst->meter.Process();
	*peakL = inst->meter.PeakL();
	*peakR = inst->meter.PeakR();
	*rmsL = inst->meter.RmsL();
	*rmsR = inst->meter.RmsR();
}
#if defined(AE_EX_DRAWS_RESPONSE) && AE_EX_DRAWS_RESPONSE
void EdOverlay(void* ctx, ae::examples::detail::AeEditorCanvas& c, int w,
			   int h) {
	Instance* inst = static_cast<Instance*>(ctx);
	float respDb[96];
	for (int i = 0; i < 96; ++i) {
		const float t = static_cast<float>(i) / 95.0f;
		const float freq = 20.0f * std::pow(1000.0f, t); // 20 Hz..20 kHz
		const float mag = inst->processor.MagnitudeResponse(freq);
		respDb[i] = mag > 1.0e-4f ? 20.0f * std::log10(mag) : -80.0f;
	}
	ae::examples::detail::AeDrawResponseOverlay(c, w, h, true, respDb, 96);
}
#endif

bool GuiIsApiSupported(const clap_plugin_t*, const char* api, bool is_floating) {
#if defined(_WIN32)
	return !is_floating && api && std::strcmp(api, CLAP_WINDOW_API_WIN32) == 0;
#else
	(void)api;
	(void)is_floating;
	return false; // NSView/X11 glue TODO (see AGENTS.md in exported bundles)
#endif
}

bool GuiGetPreferredApi(const clap_plugin_t*, const char** api,
						bool* is_floating) {
#if defined(_WIN32)
	*api = CLAP_WINDOW_API_WIN32;
	*is_floating = false;
	return true;
#else
	(void)api;
	(void)is_floating;
	return false;
#endif
}

bool GuiCreate(const clap_plugin_t* plugin, const char* api, bool is_floating) {
#if defined(_WIN32)
	if (is_floating || !api || std::strcmp(api, CLAP_WINDOW_API_WIN32) != 0)
		return false;
	Instance* inst = GetInstance(plugin);
	if (inst->editor) return true;
	auto* st = new ae::examples::detail::AeEditorState();
	st->title = AE_EX_NAME;
	st->params.count =
		static_cast<uint32_t>(inst->processor.NumParameters());
	st->params.name = &EdName;
	st->params.value = &EdValue;
	st->params.minValue = &EdMin;
	st->params.maxValue = &EdMax;
	st->params.setValue = &EdSetValue;
	st->params.spectrumBands = &EdSpectrum;
	st->params.levels = &EdLevels;
#if defined(AE_EX_DRAWS_RESPONSE) && AE_EX_DRAWS_RESPONSE
	st->params.overlay = &EdOverlay;
#endif
	st->params.ctx = inst;
	if (!ae::examples::detail::AeEditorCreateWindow(*st, nullptr)) {
		delete st;
		return false;
	}
	inst->editor = st;
	return true;
#else
	(void)plugin;
	(void)api;
	(void)is_floating;
	return false;
#endif
}

void GuiDestroy(const clap_plugin_t* plugin) {
	Instance* inst = GetInstance(plugin);
	if (inst->editor) {
		ae::examples::detail::AeEditorDestroyWindow(*inst->editor);
		delete inst->editor;
		inst->editor = nullptr;
	}
}

bool GuiSetScale(const clap_plugin_t* plugin, double scale) {
	Instance* inst = GetInstance(plugin);
	if (!inst->editor) return false;
	inst->editor->scale = scale;
	return true;
}

bool GuiGetSize(const clap_plugin_t* plugin, uint32_t* width,
				uint32_t* height) {
	Instance* inst = GetInstance(plugin);
	if (!inst->editor) return false;
	*width = static_cast<uint32_t>(inst->editor->width);
	*height = static_cast<uint32_t>(inst->editor->height);
	return true;
}

bool GuiCanResize(const clap_plugin_t*) { return false; }

bool GuiGetResizeHints(const clap_plugin_t*, clap_gui_resize_hints_t* hints) {
	hints->can_resize_horizontally = false;
	hints->can_resize_vertically = false;
	hints->preserve_aspect_ratio = false;
	hints->aspect_ratio_width = 0;
	hints->aspect_ratio_height = 0;
	return true;
}

bool GuiAdjustSize(const clap_plugin_t*, uint32_t*, uint32_t*) { return false; }

bool GuiSetSize(const clap_plugin_t* plugin, uint32_t width, uint32_t height) {
	Instance* inst = GetInstance(plugin);
	if (!inst->editor) return false;
	ae::examples::detail::AeEditorResize(*inst->editor,
										 static_cast<int>(width),
										 static_cast<int>(height));
	return true;
}

bool GuiSetParent(const clap_plugin_t* plugin, const clap_window_t* window) {
#if defined(_WIN32)
	Instance* inst = GetInstance(plugin);
	if (!inst->editor || !window ||
		std::strcmp(window->api, CLAP_WINDOW_API_WIN32) != 0)
		return false;
	SetParent(inst->editor->hwnd, static_cast<HWND>(window->win32));
	ae::examples::detail::AeEditorFitToParent(*inst->editor);
	ShowWindow(inst->editor->hwnd, SW_SHOW);
	return true;
#else
	(void)plugin;
	(void)window;
	return false;
#endif
}

bool GuiSetTransient(const clap_plugin_t*, const clap_window_t*) { return false; }
void GuiSuggestTitle(const clap_plugin_t*, const char*) {}

bool GuiShow(const clap_plugin_t* plugin) {
#if defined(_WIN32)
	Instance* inst = GetInstance(plugin);
	if (!inst->editor) return false;
	ShowWindow(inst->editor->hwnd, SW_SHOW);
	return true;
#else
	(void)plugin;
	return false;
#endif
}

bool GuiHide(const clap_plugin_t* plugin) {
#if defined(_WIN32)
	Instance* inst = GetInstance(plugin);
	if (!inst->editor) return false;
	ShowWindow(inst->editor->hwnd, SW_HIDE);
	return true;
#else
	(void)plugin;
	return false;
#endif
}

const clap_plugin_gui_t kGuiExt = {
	GuiIsApiSupported, GuiGetPreferredApi, GuiCreate,   GuiDestroy,
	GuiSetScale,	   GuiGetSize,		 GuiCanResize, GuiGetResizeHints,
	GuiAdjustSize,	   GuiSetSize,		 GuiSetParent, GuiSetTransient,
	GuiSuggestTitle,   GuiShow,			 GuiHide,
};
#endif // AE_EX_HAS_EDITOR

const void* PluginGetExtension(const clap_plugin_t*, const char* id) {
	if (std::strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0) return &kAudioPorts;
	if (std::strcmp(id, CLAP_EXT_PARAMS) == 0) return &kParamsExt;
	if (std::strcmp(id, CLAP_EXT_STATE) == 0) return &kStateExt;
	if (std::strcmp(id, CLAP_EXT_NOTE_PORTS) == 0) return &kNotePortsExt;
#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
	if (std::strcmp(id, CLAP_EXT_GUI) == 0) return &kGuiExt;
#endif
	return nullptr;
}

// --- clap.plugin-factory ----------------------------------------------------

uint32_t FactoryGetPluginCount(const clap_plugin_factory_t*) { return 1; }

const clap_plugin_descriptor_t* FactoryGetPluginDescriptor(const clap_plugin_factory_t*,
														   uint32_t index) {
	return index == 0 ? &kDescriptor : nullptr;
}

const clap_plugin_t* FactoryCreatePlugin(const clap_plugin_factory_t*,
										 const clap_host_t* host,
										 const char* plugin_id) {
	if (std::strcmp(plugin_id, AE_EX_CLAP_ID) != 0) return nullptr;
	auto* plugin = new clap_plugin_t{};
	plugin->desc = &kDescriptor;
	auto* inst = new Instance();
	inst->host = host;
	plugin->plugin_data = inst;
	plugin->init = PluginInit;
	plugin->destroy = PluginDestroy;
	plugin->activate = PluginActivate;
	plugin->deactivate = PluginDeactivate;
	plugin->start_processing = PluginStartProcessing;
	plugin->stop_processing = PluginStopProcessing;
	plugin->reset = PluginReset;
	plugin->process = PluginProcess;
	plugin->get_extension = PluginGetExtension;
	plugin->on_main_thread = nullptr;
	return plugin;
}

const clap_plugin_factory_t kFactory = {
	FactoryGetPluginCount,
	FactoryGetPluginDescriptor,
	FactoryCreatePlugin,
};

bool EntryInit(const char*) { return true; }
void EntryDeinit() {}
const void* EntryGetFactory(const char* factory_id) {
	if (std::strcmp(factory_id, CLAP_PLUGIN_FACTORY_ID) == 0) return &kFactory;
	return nullptr;
}

} // namespace

extern "C" {

const clap_plugin_entry_t clap_entry = {
	CLAP_VERSION,
	EntryInit,
	EntryDeinit,
	EntryGetFactory,
};

} // extern "C"

#endif // AE_FORMAT_CLAP

#if defined(AE_FORMAT_VST3)
// ---------------------------------------------------------------------------
// VST3 entry point (single-component effect: processor + controller in one)
// ---------------------------------------------------------------------------

// NOTE: vstsinglecomponenteffect.h must come first - it macro-renames
// setState/getState to setEditorState/getEditorState while including the
// edit-controller headers, so those headers must not be included before it.
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "public.sdk/source/vst/vstparameters.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/base/funknownimpl.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ustring.h"
#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstplugview.h"
#include "base/source/fobject.h"
#endif

namespace Steinberg {
namespace Vst {
namespace {

static const FUID kProcessorUID(AE_EX_VST3_UID);

// Convert a UTF-8 string into a fixed-size TChar buffer (UTF-16 on Windows,
// UTF-32 elsewhere), with surrogate pairs for code points above U+FFFF.
void Utf8ToTChar(const char* utf8, TChar* out, int32 maxChars) {
	int32 written = 0;
	const auto* p = reinterpret_cast<const unsigned char*>(utf8);
	while (*p && written < maxChars - 1) {
		uint32_t cp = 0;
		const unsigned char c = *p;
		if (c < 0x80) {
			cp = c;
			++p;
		} else if ((c & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
			cp = ((c & 0x1F) << 6) | (p[1] & 0x3F);
			p += 2;
		} else if ((c & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
			cp = ((c & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
			p += 3;
		} else if ((c & 0xF8) == 0xF0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 &&
				   (p[3] & 0xC0) == 0x80) {
			cp = ((c & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) |
				 (p[3] & 0x3F);
			p += 4;
		} else {
			cp = 0xFFFD;
			++p;
		}
		if (sizeof(TChar) == 2 && cp > 0xFFFF) {
			if (written + 2 >= maxChars) break;
			cp -= 0x10000;
			out[written++] = static_cast<TChar>(0xD800 + (cp >> 10));
			out[written++] = static_cast<TChar>(0xDC00 + (cp & 0x3FF));
		} else {
			out[written++] = static_cast<TChar>(cp);
		}
	}
	out[written] = 0;
}

SpeakerArrangement ArrangementFor(int32 channels) {
	return SpeakerArrangement(channels == 1 ? SpeakerArr::kMono : SpeakerArr::kStereo);
}

} // namespace

class AeExamplePlugin final : public SingleComponentEffect {
public:
	AeExamplePlugin() = default;

	static FUnknown* createInstance(void* /*context*/) {
		return static_cast<IAudioProcessor*>(new AeExamplePlugin);
	}

	tresult PLUGIN_API initialize(FUnknown* context) SMTG_OVERRIDE {
		const tresult result = SingleComponentEffect::initialize(context);
		if (result != kResultOk) return result;
		if (AE_EX_NUM_INPUTS > 0)
			addAudioInput(STR16("Input"), ArrangementFor(AE_EX_NUM_INPUTS));
		if (AE_EX_NUM_OUTPUTS > 0)
			addAudioOutput(STR16("Output"), ArrangementFor(AE_EX_NUM_OUTPUTS));
		if (AE_EX_IS_SYNTH) addEventInput(STR16("MIDI"));
		const auto& params = processor_.Parameters();
		for (uint32_t i = 0; i < params.size(); ++i) {
			const auto& p = params[i];
			TChar titleBuf[128];
			const ae::String& disp = p.label.Empty() ? p.name : p.label;
			Utf8ToTChar(disp.Std().c_str(), titleBuf, 128);
			TChar unitsBuf[128];
			Utf8ToTChar(p.unit.Std().c_str(), unitsBuf, 128);
			parameters.addParameter(new RangeParameter(
				titleBuf, static_cast<ParamID>(i + 1), unitsBuf, p.minValue, p.maxValue,
				p.ToReal(p.defaultValue), kStepCountContinuous,
				ParameterInfo::kCanAutomate));
		}
		return result;
	}

	tresult PLUGIN_API canProcessSampleSize(int32 symbolicSampleSize) SMTG_OVERRIDE {
		// Examples process 32-bit float only.
		return symbolicSampleSize == kSample32 ? kResultTrue : kResultFalse;
	}

	tresult PLUGIN_API setupProcessing(ProcessSetup& setup) SMTG_OVERRIDE {
		ae::ProcessSpec spec;
		spec.sampleRate = static_cast<ae::u32>(setup.sampleRate);
		spec.numChannels = static_cast<ae::u32>(ae::examples::detail::kChannels);
		spec.maxBlockSize = static_cast<ae::u32>(setup.maxSamplesPerBlock);
		processor_.Prepare(spec);
#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
		analyzer_.Init(2048, setup.sampleRate);
		meter_.Reset();
#endif
		return kResultOk;
	}

	tresult PLUGIN_API setBusArrangements(SpeakerArrangement*, int32,
										  SpeakerArrangement*, int32) SMTG_OVERRIDE {
		// Accept the host arrangement; the bus layout is fixed by the example.
		return kResultOk;
	}

	tresult PLUGIN_API process(ProcessData& data) SMTG_OVERRIDE {
		if (data.numSamples == 0 || data.numOutputs == 0) return kResultOk;
		// Host parameter values -> processor (normalized).
		const auto& params = processor_.Parameters();
		for (uint32_t i = 0; i < params.size(); ++i) {
			if (auto* p = parameters.getParameter(static_cast<ParamID>(i + 1)))
				processor_.SetParameter(static_cast<ae::i32>(i),
										static_cast<float>(p->getNormalized()));
		}
		// MIDI note events -> processor voice (sample offsets ignored).
		if (data.inputEvents) {
			const int32 count = data.inputEvents->getEventCount();
			for (int32 i = 0; i < count; ++i) {
				Event ev{};
				if (data.inputEvents->getEvent(i, ev) != kResultOk) continue;
				if (ev.type == Event::kNoteOnEvent)
					processor_.NoteOn(ev.noteOn.pitch,
									  static_cast<float>(ev.noteOn.velocity));
				else if (ev.type == Event::kNoteOffEvent)
					processor_.NoteOff(ev.noteOff.pitch);
			}
		}
		const float* inPtrs[ae::examples::detail::kMaxChannels] = {};
		float* outPtrs[ae::examples::detail::kMaxChannels] = {};
		const int32 numOutCh = data.outputs[0].numChannels;
		const int32 outCount = numOutCh < static_cast<int32>(ae::examples::detail::kMaxChannels)
								   ? numOutCh
								   : static_cast<int32>(ae::examples::detail::kMaxChannels);
		for (int32 ch = 0; ch < outCount; ++ch)
			outPtrs[ch] = data.outputs[0].channelBuffers32[ch];
		if (AE_EX_NUM_INPUTS > 0 && data.numInputs > 0) {
			const int32 numInCh = data.inputs[0].numChannels;
			const int32 inCount =
				numInCh < static_cast<int32>(ae::examples::detail::kMaxChannels)
					? numInCh
					: static_cast<int32>(ae::examples::detail::kMaxChannels);
			for (int32 ch = 0; ch < inCount; ++ch)
				inPtrs[ch] = data.inputs[0].channelBuffers32[ch];
		}
		const float* const* inputs =
			(AE_EX_NUM_INPUTS > 0) ? static_cast<const float* const*>(inPtrs) : nullptr;
		processor_.ProcessBlock(inputs, outPtrs, static_cast<ae::u32>(outCount),
								static_cast<ae::u32>(data.numSamples));
#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
		ae::examples::detail::AeFeedAnalysis(
			analyzer_, meter_, outPtrs, static_cast<uint32_t>(outCount),
			static_cast<uint32_t>(data.numSamples));
#endif
		return kResultOk;
	}

	tresult PLUGIN_API setState(IBStream* state) SMTG_OVERRIDE {
		const auto& params = processor_.Parameters();
		for (uint32_t i = 0; i < params.size(); ++i) {
			double v = params[i].defaultValue;
			int32 read = 0;
			if (state->read(&v, sizeof(v), &read) != kResultOk || read != sizeof(v))
				return kResultFalse;
			processor_.SetParameter(static_cast<ae::i32>(i), static_cast<float>(v));
			if (auto* p = parameters.getParameter(static_cast<ParamID>(i + 1)))
				p->setNormalized(v);
		}
		return kResultOk;
	}

	tresult PLUGIN_API getState(IBStream* state) SMTG_OVERRIDE {
		const auto& params = processor_.Parameters();
		for (uint32_t i = 0; i < params.size(); ++i) {
			double v = params[i].defaultValue;
			if (auto* p = parameters.getParameter(static_cast<ParamID>(i + 1)))
				v = p->getNormalized();
			int32 written = 0;
			if (state->write(&v, sizeof(v), &written) != kResultOk) return kResultFalse;
		}
		return kResultOk;
	}

	OBJ_METHODS(AeExamplePlugin, SingleComponentEffect)
	REFCOUNT_METHODS(SingleComponentEffect)

#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
	// Editor support: createView() is defined after AeEditorView below.
	IPlugView* PLUGIN_API createView(FIDString name) SMTG_OVERRIDE;

	uint32_t EditorParamCount() {
		return static_cast<uint32_t>(processor_.NumParameters());
	}
	const char* EditorParamName(uint32_t i) {
		static thread_local std::string buf;
		const auto& p = processor_.Parameters()[i];
		buf = (p.label.Empty() ? p.name : p.label).Std();
		return buf.c_str();
	}
	double EditorParamValue(uint32_t i) {
		auto* prm = parameters.getParameter(static_cast<ParamID>(i + 1));
		return prm ? prm->toPlain(prm->getNormalized()) : 0.0;
	}
	double EditorParamMin(uint32_t i) {
		return processor_.Parameters()[i].minValue;
	}
	double EditorParamMax(uint32_t i) {
		return processor_.Parameters()[i].maxValue;
	}
	void EditorSetParam(uint32_t i, double real) {
		auto* prm = parameters.getParameter(static_cast<ParamID>(i + 1));
		if (!prm) return;
		prm->setNormalized(prm->toNormalized(real));
		if (auto* handler = getComponentHandler())
			handler->performEdit(static_cast<ParamID>(i + 1),
								 prm->getNormalized());
	}
	void EditorBeginParam(uint32_t i) {
		if (auto* handler = getComponentHandler())
			handler->beginEdit(static_cast<ParamID>(i + 1));
	}
	void EditorEndParam(uint32_t i) {
		if (auto* handler = getComponentHandler())
			handler->endEdit(static_cast<ParamID>(i + 1));
	}
	int EditorSpectrumBands(float* outDb, int maxBands) {
		analyzer_.Process();
		const int bands = maxBands < 48 ? maxBands : 48;
		for (int i = 0; i < bands; ++i)
			outDb[i] = analyzer_.BandLevelDb(i, bands);
		return bands;
	}
	void EditorLevels(float* peakL, float* peakR, float* rmsL, float* rmsR) {
		meter_.Process();
		*peakL = meter_.PeakL();
		*peakR = meter_.PeakR();
		*rmsL = meter_.RmsL();
		*rmsR = meter_.RmsR();
	}
#if defined(AE_EX_DRAWS_RESPONSE) && AE_EX_DRAWS_RESPONSE
	void EditorDrawOverlay(ae::examples::detail::AeEditorCanvas& c, int w,
						   int h) {
		float respDb[96];
		for (int i = 0; i < 96; ++i) {
			const float t = static_cast<float>(i) / 95.0f;
			const float freq = 20.0f * std::pow(1000.0f, t); // 20 Hz..20 kHz
			const float mag = processor_.MagnitudeResponse(freq);
			respDb[i] = mag > 1.0e-4f ? 20.0f * std::log10(mag) : -80.0f;
		}
		ae::examples::detail::AeDrawResponseOverlay(c, w, h, true, respDb, 96);
	}
#endif

private:
	ae::dsp::SpectrumAnalyzer analyzer_;
	ae::dsp::LevelMeter meter_;
#endif

private:
	AE_EX_PROCESSOR_TYPE processor_;
};

#if defined(AE_EX_HAS_EDITOR) && AE_EX_HAS_EDITOR
namespace {

const char* AeEdName(void* ctx, uint32_t i) {
	return static_cast<AeExamplePlugin*>(ctx)->EditorParamName(i);
}
double AeEdValue(void* ctx, uint32_t i) {
	return static_cast<AeExamplePlugin*>(ctx)->EditorParamValue(i);
}
double AeEdMin(void* ctx, uint32_t i) {
	return static_cast<AeExamplePlugin*>(ctx)->EditorParamMin(i);
}
double AeEdMax(void* ctx, uint32_t i) {
	return static_cast<AeExamplePlugin*>(ctx)->EditorParamMax(i);
}
void AeEdSetValue(void* ctx, uint32_t i, double real) {
	static_cast<AeExamplePlugin*>(ctx)->EditorSetParam(i, real);
}
void AeEdBegin(void* ctx, uint32_t i) {
	static_cast<AeExamplePlugin*>(ctx)->EditorBeginParam(i);
}
void AeEdEnd(void* ctx, uint32_t i) {
	static_cast<AeExamplePlugin*>(ctx)->EditorEndParam(i);
}
int AeEdSpectrum(void* ctx, float* outDb, int maxBands) {
	return static_cast<AeExamplePlugin*>(ctx)->EditorSpectrumBands(outDb,
																	maxBands);
}
void AeEdLevels(void* ctx, float* peakL, float* peakR, float* rmsL,
				float* rmsR) {
	static_cast<AeExamplePlugin*>(ctx)->EditorLevels(peakL, peakR, rmsL, rmsR);
}
#if defined(AE_EX_DRAWS_RESPONSE) && AE_EX_DRAWS_RESPONSE
void AeEdOverlay(void* ctx, ae::examples::detail::AeEditorCanvas& c, int w,
				 int h) {
	static_cast<AeExamplePlugin*>(ctx)->EditorDrawOverlay(c, w, h);
}
#endif

} // namespace

// VST3 editor view: owns the shared AeEditorState window (HWND child on
// Windows; other platforms report unsupported until NSView/X11 glue lands).
class AeEditorView final : public FObject, public IPlugView, public IParameterFinder {
public:
	explicit AeEditorView(AeExamplePlugin* controller)
		: controller_(controller) {}
	~AeEditorView() override {
		if (state_) {
			::ae::examples::detail::AeEditorDestroyWindow(*state_);
			delete state_;
		}
	}

	tresult PLUGIN_API isPlatformTypeSupported(FIDString type) SMTG_OVERRIDE {
#if defined(_WIN32)
		return (type && std::strcmp(type, kPlatformTypeHWND) == 0)
				   ? kResultTrue
				   : kResultFalse;
#else
		(void)type;
		return kResultFalse;
#endif
	}

	tresult PLUGIN_API attached(void* parent, FIDString type) SMTG_OVERRIDE {
#if defined(_WIN32)
		if (!type || std::strcmp(type, kPlatformTypeHWND) != 0)
			return kResultFalse;
		if (!state_) {
			state_ = new ::ae::examples::detail::AeEditorState();
			state_->title = AE_EX_NAME;
			state_->params.count = controller_->EditorParamCount();
			state_->params.name = &AeEdName;
			state_->params.value = &AeEdValue;
			state_->params.minValue = &AeEdMin;
			state_->params.maxValue = &AeEdMax;
			state_->params.setValue = &AeEdSetValue;
			state_->params.editBegin = &AeEdBegin;
			state_->params.editEnd = &AeEdEnd;
			state_->params.spectrumBands = &AeEdSpectrum;
			state_->params.levels = &AeEdLevels;
#if defined(AE_EX_DRAWS_RESPONSE) && AE_EX_DRAWS_RESPONSE
			state_->params.overlay = &AeEdOverlay;
#endif
			state_->params.ctx = controller_;
		}
		if (!::ae::examples::detail::AeEditorCreateWindow(
				*state_, static_cast<HWND>(parent)))
			return kResultFalse;
		::ae::examples::detail::AeEditorFitToParent(*state_);
		return kResultOk;
#else
		(void)parent;
		(void)type;
		return kResultFalse;
#endif
	}

	tresult PLUGIN_API removed() SMTG_OVERRIDE {
		if (state_) ::ae::examples::detail::AeEditorDestroyWindow(*state_);
		return kResultOk;
	}

	tresult PLUGIN_API onWheel(float) SMTG_OVERRIDE { return kResultFalse; }
	tresult PLUGIN_API onKeyDown(char16, int16, int16) SMTG_OVERRIDE {
		return kResultFalse;
	}
	tresult PLUGIN_API onKeyUp(char16, int16, int16) SMTG_OVERRIDE {
		return kResultFalse;
	}

	tresult PLUGIN_API getSize(ViewRect* size) SMTG_OVERRIDE {
		if (!size) return kInvalidArgument;
		size->left = 0;
		size->top = 0;
		size->right = state_ ? state_->width : 640;
		size->bottom = state_ ? state_->height : 360;
		return kResultOk;
	}

	tresult PLUGIN_API onSize(ViewRect* newSize) SMTG_OVERRIDE {
		if (!newSize) return kInvalidArgument;
		if (state_)
			::ae::examples::detail::AeEditorResize(*state_, newSize->getWidth(),
												   newSize->getHeight());
		return kResultOk;
	}

	tresult PLUGIN_API onFocus(TBool) SMTG_OVERRIDE { return kResultOk; }

	tresult PLUGIN_API setFrame(IPlugFrame* frame) SMTG_OVERRIDE {
		frame_ = frame;
		return kResultOk;
	}

	tresult PLUGIN_API canResize() SMTG_OVERRIDE { return kResultFalse; }
	tresult PLUGIN_API checkSizeConstraint(ViewRect*) SMTG_OVERRIDE {
		return kResultFalse;
	}

	tresult PLUGIN_API findParameter(int32 xPos, int32 yPos,
									 ParamID& resultTag) SMTG_OVERRIDE {
		if (!state_) return kResultFalse;
		if (state_->hits.empty())
			::ae::examples::detail::PaintAeEditor(
				state_->canvas, state_->width, state_->height, state_->title,
				state_->params, &state_->hits);
		const int hit = ::ae::examples::detail::AeEditorHitTest(
			state_->hits, static_cast<float>(xPos), static_cast<float>(yPos));
		if (hit < 0) return kResultFalse;
		resultTag = static_cast<ParamID>(state_->hits[hit].param + 1);
		return kResultOk;
	}

	DEF_INTERFACES_2(IPlugView, IParameterFinder, FObject)
	REFCOUNT_METHODS(FObject)
	OBJ_METHODS(AeEditorView, FObject)

private:
	AeExamplePlugin* controller_ = nullptr;
	::ae::examples::detail::AeEditorState* state_ = nullptr;
	IPlugFrame* frame_ = nullptr;
};

IPlugView* PLUGIN_API AeExamplePlugin::createView(FIDString name) {
	if (name && std::strcmp(name, ViewType::kEditor) == 0)
		return new AeEditorView(this);
	return nullptr;
}
#endif // AE_EX_HAS_EDITOR

} // namespace Vst
} // namespace Steinberg

BEGIN_FACTORY_DEF(AE_EX_VENDOR, AE_EX_URL, AE_EX_EMAIL)
DEF_CLASS2(INLINE_UID_FROM_FUID(Steinberg::Vst::kProcessorUID),
		   PClassInfo::kManyInstances,
		   kVstAudioEffectClass, // macro (string literal), must stay unqualified
		   AE_EX_NAME,
		   0, // single-component effects are not distributable
		   AE_EX_VST3_CATEGORY,
		   AE_EX_VERSION,
		   kVstVersionString, // macro (string literal), must stay unqualified
		   Steinberg::Vst::AeExamplePlugin::createInstance)
END_FACTORY

#endif // AE_FORMAT_VST3

#if defined(AE_FORMAT_STANDALONE)
// ---------------------------------------------------------------------------
// Standalone console app: renders/processes WAV files without a DAW.
//   <name> [input.wav] [output.wav]
// With no input it renders a demo signal (440 Hz sine for effects, a short
// note melody for synths) through the processor at its default parameters.
// No audio device is opened.
// ---------------------------------------------------------------------------
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#endif
namespace {

struct AeExWavData {
	ae::u32 sampleRate = 48000;
	ae::u32 channels = 0;
	std::vector<float> samples; // interleaved
};

ae::u32 AeExReadU32(const unsigned char* p) {
	return static_cast<ae::u32>(p[0]) | (static_cast<ae::u32>(p[1]) << 8) |
		   (static_cast<ae::u32>(p[2]) << 16) | (static_cast<ae::u32>(p[3]) << 24);
}

uint16_t AeExReadU16(const unsigned char* p) {
	return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

// Minimal WAV reader: PCM16 and float32, interleaved. Returns false on any
// unsupported/malformed file.
bool AeExReadWav(const char* path, AeExWavData& out) {
	FILE* f = std::fopen(path, "rb");
	if (!f) return false;
	std::fseek(f, 0, SEEK_END);
	const long size = std::ftell(f);
	std::fseek(f, 0, SEEK_SET);
	if (size < 44) { std::fclose(f); return false; }
	std::vector<unsigned char> bytes(static_cast<size_t>(size));
	if (std::fread(bytes.data(), 1, bytes.size(), f) != bytes.size()) {
		std::fclose(f);
		return false;
	}
	std::fclose(f);
	if (std::memcmp(bytes.data(), "RIFF", 4) != 0 ||
		std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
		return false;
	uint16_t format = 0, channels = 0, bits = 0;
	ae::u32 sampleRate = 0;
	const unsigned char* data = nullptr;
	ae::u32 dataBytes = 0;
	for (size_t off = 12; off + 8 <= bytes.size();) {
		const unsigned char* chunk = bytes.data() + off;
		const ae::u32 chunkSize = AeExReadU32(chunk + 4);
		if (std::memcmp(chunk, "fmt ", 4) == 0 && chunkSize >= 16 &&
			off + 8 + 16 <= bytes.size()) {
			format = AeExReadU16(chunk + 8);
			channels = AeExReadU16(chunk + 10);
			sampleRate = AeExReadU32(chunk + 12);
			bits = AeExReadU16(chunk + 22);
		} else if (std::memcmp(chunk, "data", 4) == 0) {
			data = chunk + 8;
			dataBytes = chunkSize;
			if (off + 8 + dataBytes > bytes.size())
				dataBytes = static_cast<ae::u32>(bytes.size() - (off + 8));
		}
		off += 8 + chunkSize + (chunkSize & 1u);
	}
	if (!data || channels == 0 || sampleRate == 0) return false;
	const bool isPcm16 = (format == 1 && bits == 16);
	const bool isFloat = (format == 3 && bits == 32);
	if (!isPcm16 && !isFloat) return false;
	const ae::u32 frameBytes = channels * (isPcm16 ? 2u : 4u);
	const ae::u32 frames = dataBytes / frameBytes;
	out.sampleRate = sampleRate;
	out.channels = channels;
	out.samples.resize(static_cast<size_t>(frames) * channels);
	for (ae::u32 i = 0; i < frames * channels; ++i) {
		if (isPcm16) {
			const int16_t v = static_cast<int16_t>(AeExReadU16(data + i * 2));
			out.samples[i] = static_cast<float>(v) / 32768.0f;
		} else {
			float v = 0.0f;
			std::memcpy(&v, data + i * 4, 4);
			out.samples[i] = v;
		}
	}
	return true;
}

void AeExWriteU32(FILE* f, ae::u32 v) {
	const unsigned char b[4] = {static_cast<unsigned char>(v),
								static_cast<unsigned char>(v >> 8),
								static_cast<unsigned char>(v >> 16),
								static_cast<unsigned char>(v >> 24)};
	std::fwrite(b, 1, 4, f);
}

void AeExWriteU16(FILE* f, uint16_t v) {
	const unsigned char b[2] = {static_cast<unsigned char>(v),
								static_cast<unsigned char>(v >> 8)};
	std::fwrite(b, 1, 2, f);
}

// PCM16 WAV writer (interleaved float in [-1, 1]).
bool AeExWriteWav(const char* path, const AeExWavData& in) {
	FILE* f = std::fopen(path, "wb");
	if (!f) return false;
	const ae::u32 dataBytes = static_cast<ae::u32>(in.samples.size() * 2);
	const ae::u32 byteRate = in.sampleRate * in.channels * 2;
	std::fwrite("RIFF", 1, 4, f);
	AeExWriteU32(f, 36 + dataBytes);
	std::fwrite("WAVE", 1, 4, f);
	std::fwrite("fmt ", 1, 4, f);
	AeExWriteU32(f, 16);
	AeExWriteU16(f, 1); // PCM
	AeExWriteU16(f, static_cast<uint16_t>(in.channels));
	AeExWriteU32(f, in.sampleRate);
	AeExWriteU32(f, byteRate);
	AeExWriteU16(f, static_cast<uint16_t>(in.channels * 2));
	AeExWriteU16(f, 16);
	std::fwrite("data", 1, 4, f);
	AeExWriteU32(f, dataBytes);
	for (float s : in.samples) {
		if (s > 1.0f) s = 1.0f;
		if (s < -1.0f) s = -1.0f;
		AeExWriteU16(f, static_cast<uint16_t>(static_cast<int16_t>(s * 32767.0f)));
	}
	const bool ok = std::fclose(f) == 0;
	return ok;
}

} // namespace

int main(int argc, char** argv) {
	const char* inPath = argc > 1 ? argv[1] : nullptr;
	const char* outPath = argc > 2 ? argv[2] : AE_EX_NAME "_standalone.wav";

	AeExWavData in;
	const bool haveInput = inPath && AeExReadWav(inPath, in);
	if (inPath && !haveInput) {
		std::fprintf(stderr, "error: cannot read '%s' (PCM16/float32 WAV supported)\n", inPath);
		return 1;
	}
	const ae::u32 sampleRate = haveInput ? in.sampleRate : 48000;
	ae::u32 channels = haveInput ? in.channels
								 : static_cast<ae::u32>(AE_EX_NUM_OUTPUTS > 0 ? AE_EX_NUM_OUTPUTS : 2);
	if (channels == 0) channels = 2;
	if (channels > 16) channels = 16;

	// Build the input signal (planar). Synths render the demo melody into
	// zeroed buffers; effects process the input file or a demo sine.
	ae::u32 frames = 0;
	std::vector<std::vector<float>> planar;
	if (AE_EX_IS_SYNTH) {
		frames = sampleRate * 8 / 5; // 4 notes x 0.4 s
		planar.assign(channels, std::vector<float>(frames, 0.0f));
	} else if (haveInput) {
		frames = static_cast<ae::u32>(in.samples.size() / channels);
		planar.assign(channels, std::vector<float>(frames, 0.0f));
		for (ae::u32 i = 0; i < frames; ++i)
			for (ae::u32 c = 0; c < channels; ++c)
				planar[c][i] = in.samples[static_cast<size_t>(i) * channels + c];
	} else {
		frames = sampleRate; // 1 s demo sine at -6 dB
		planar.assign(channels, std::vector<float>(frames, 0.0f));
		for (ae::u32 i = 0; i < frames; ++i) {
			const float v = 0.5f * static_cast<float>(std::sin(6.283185307179586 * 440.0 *
				static_cast<double>(i) / static_cast<double>(sampleRate)));
			for (ae::u32 c = 0; c < channels; ++c) planar[c][i] = v;
		}
	}

	AE_EX_PROCESSOR_TYPE processor;
	ae::ProcessSpec spec;
	spec.sampleRate = sampleRate;
	spec.numChannels = channels;
	spec.maxBlockSize = 4096;
	processor.Prepare(spec);

	const ae::u32 blockSize = 4096;
	const ae::u32 noteLen = sampleRate * 2 / 5;
	const int notes[4] = {60, 64, 67, 72};
	int currentNote = -1;
	for (ae::u32 pos = 0; pos < frames; pos += blockSize) {
		const ae::u32 n = (frames - pos < blockSize) ? (frames - pos) : blockSize;
		if (AE_EX_IS_SYNTH) {
			const int idx = static_cast<int>(pos / noteLen);
			if (idx != currentNote) {
				if (currentNote >= 0) processor.NoteOff(notes[currentNote]);
				if (idx < 4) processor.NoteOn(notes[idx], 0.9f);
				currentNote = idx;
			}
		}
		const float* inPtrs[16] = {};
		float* outPtrs[16] = {};
		for (ae::u32 c = 0; c < channels; ++c) {
			inPtrs[c] = planar[c].data() + pos;
			outPtrs[c] = planar[c].data() + pos;
		}
		processor.ProcessBlock(AE_EX_IS_SYNTH ? nullptr : inPtrs, outPtrs, channels, n);
	}
	if (AE_EX_IS_SYNTH && currentNote >= 0 && currentNote < 4)
		processor.NoteOff(notes[currentNote]);

	AeExWavData out;
	out.sampleRate = sampleRate;
	out.channels = channels;
	out.samples.resize(static_cast<size_t>(frames) * channels);
	for (ae::u32 i = 0; i < frames; ++i)
		for (ae::u32 c = 0; c < channels; ++c)
			out.samples[static_cast<size_t>(i) * channels + c] = planar[c][i];

	if (!AeExWriteWav(outPath, out)) {
		std::fprintf(stderr, "error: cannot write '%s'\n", outPath);
		return 1;
	}
	const double seconds = channels > 0
		? static_cast<double>(frames) / static_cast<double>(sampleRate)
		: 0.0;
	std::printf("%s standalone: wrote %s (%u Hz, %u ch, %.2f s)\n",
				AE_EX_NAME, outPath, sampleRate, channels, seconds);
	return 0;
}

#if defined(_WIN32)
// WinMain wrapper for GUI subsystem (WIN32_EXECUTABLE TRUE).
// Forwards command-line arguments to main().
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
	int argc = 0;
	LPWSTR* argvW = CommandLineToArgvW(GetCommandLineW(), &argc);
	if (!argvW) return 1;
	char** argv = new char*[argc + 1];
	for (int i = 0; i < argc; ++i) {
		const int len = WideCharToMultiByte(CP_UTF8, 0, argvW[i], -1, nullptr, 0, nullptr, nullptr);
		argv[i] = new char[len];
		WideCharToMultiByte(CP_UTF8, 0, argvW[i], -1, argv[i], len, nullptr, nullptr);
	}
	argv[argc] = nullptr;
	const int rc = main(argc, argv);
	for (int i = 0; i < argc; ++i) delete[] argv[i];
	delete[] argv;
	LocalFree(argvW);
	return rc;
}
#endif

#endif // AE_FORMAT_STANDALONE
