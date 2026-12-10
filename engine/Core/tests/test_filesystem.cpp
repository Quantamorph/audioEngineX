// M1.3 tests - Result, Path, File. Returns non-zero on failure.
#include <ae/core/Core.h>

#include <cstdio>
#include <string>

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestResult() {
	auto ok = ae::Result<int>(42);
	Check(ok.HasValue(), "result ok has value");
	Check(ok.Value() == 42, "result ok value");

	ae::Error err(ae::String("boom"), 7);
	ae::Result<int> bad = err;
	Check(!bad.HasValue(), "result err no value");
	Check(bad.Error().Code() == 7, "result err code");
	Check(bad.Error().Message() == ae::String("boom"), "result err message");
	Check(bad.ValueOr(5) == 5, "result valueOr fallback");

	ae::Result<void> vok = ae::Ok();
	Check(vok.HasValue(), "void result ok");
	ae::Result<void> vbad = ae::Error(ae::String("x"));
	Check(!vbad.HasValue(), "void result err");
}

void TestPathBasics() {
	ae::Path p("C:\\Users\\dev\\file.txt");
	Check(p.IsAbsolute(), "win path absolute");
	Check(p.HasRoot(), "win path has root");
	Check(p.Root() == ae::Path("C:\\").ToString(), "win root");
	Check(p.Filename() == ae::String("file.txt"), "filename");
	Check(p.Stem() == ae::String("file"), "stem");
	Check(p.Extension() == ae::String(".txt"), "extension");
	Check(p.Parent() == ae::Path("C:\\Users\\dev").ToString(), "parent");

	auto elems = p.Elements();
	Check(elems.size() == 3, "elements count");
	Check(elems[0] == ae::String("Users"), "elem0");
	Check(elems[2] == ae::String("file.txt"), "elem2");
}

void TestPathNormalization() {
	// Mixed separators normalize to native.
	ae::Path p("a/b\\c/d");
	Check(p.Filename() == ae::String("d"), "mixed sep filename");
	Check(ae::Path(p.Parent()).Filename() == ae::String("c"), "mixed sep parent filename");
}

void TestPathComposition() {
	ae::Path base("C:\\root\\dir");
	ae::Path child = base.Child(ae::String("sub\\leaf.txt"));
	Check(child.Filename() == ae::String("leaf.txt"), "child filename");
	Check(ae::Path(child.Parent()).Filename() == ae::String("sub"), "child parent");

	ae::Path withExt = base.Child(ae::String("name")).WithExtension(ae::String("aeui"));
	Check(withExt.Filename() == ae::String("name.aeui"), "withExtension");

	ae::Path renamed = withExt.WithFilename(ae::String("other.dat"));
	Check(renamed.Filename() == ae::String("other.dat"), "withFilename");
	Check(renamed.Parent() == withExt.Parent(), "withFilename keeps dir");
}

void TestPathRelative() {
	ae::Path rel("foo/bar");
	Check(!rel.IsAbsolute(), "relative not absolute");
	Check(!rel.HasRoot(), "relative no root");
	Check(rel.Filename() == ae::String("bar"), "relative filename");
}

void TestFileRoundTrip() {
	ae::Path tmp;
	auto td = ae::File::TempDirectory();
	if (!td) {
		std::printf("SKIP: no temp dir\n");
		return;
	}
	tmp = td.Value().Child(ae::String("ae_test_m13.txt"));

	auto w = ae::File::WriteAllText(tmp, std::string_view("hello world"));
	Check(w.HasValue(), "write text ok");
	Check(ae::File::Exists(tmp), "exists after write");

	auto r = ae::File::ReadAllText(tmp);
	Check(r.HasValue(), "read text ok");
	if (r)
		Check(r.Value() == ae::String("hello world"), "roundtrip content");

	auto info = ae::File::Info(tmp);
	Check(info.HasValue(), "info ok");
	if (info) {
		Check(info.Value().exists, "info exists");
		Check(info.Value().type == ae::FileType::Regular, "info regular");
		Check(info.Value().size == 11, "info size");
	}

	ae::File::Remove(tmp);
	Check(!ae::File::Exists(tmp), "removed");
}

void TestFileDirectories() {
	auto td = ae::File::TempDirectory();
	if (!td) return;
	ae::Path dir = td.Value().Child(ae::String("ae_test_m13_dir"));
	ae::File::RemoveAll(dir);

	auto c = ae::File::CreateDirectories(dir);
	Check(c.HasValue(), "create dirs ok");
	Check(ae::File::IsDirectory(dir), "is directory");

	// Idempotent.
	auto c2 = ae::File::CreateDirectories(dir);
	Check(c2.HasValue(), "create dirs idempotent");

	auto list = ae::File::ListDirectory(dir);
	Check(list.HasValue(), "list dir ok");

	ae::File::RemoveAll(dir);
	Check(!ae::File::Exists(dir), "removeAll dir");
}

} // namespace

int main() {
	TestResult();
	TestPathBasics();
	TestPathNormalization();
	TestPathComposition();
	TestPathRelative();
	TestFileRoundTrip();
	TestFileDirectories();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M1.3 tests passed\n");
	return 0;
}