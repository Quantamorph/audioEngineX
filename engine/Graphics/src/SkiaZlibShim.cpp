// audioEngine Graphics - zlib symbol shim for the fetched Skia prebuilt.
//
// The pinned prebuilt Skia (aseprite/skia) bundles Chrome's zlib with
// Cr_z_-prefixed symbols (libzlib.a), but the freetype objects inside
// libskia.a were compiled against an unprefixed zlib and reference
// inflateInit2_/inflateEnd/inflateReset/inflate directly - four unresolved
// symbols at link time. These forwards bridge the two ABIs; z_stream stays
// opaque (only the pointer crosses), and the version string freetype passes
// is forwarded unchanged (both sides are zlib 1.x, which is all
// inflateInit2_ checks).
//
// Compiled only when Skia comes from the pinned fetch (AE_SKIA_FETCH);
// manual AE_SKIA_DIR builds link their own consistent zlib and must not
// see these definitions.

extern "C" {

int Cr_z_inflateInit2_(void* strm, int windowBits, const char* version, int stream_size);
int Cr_z_inflateEnd(void* strm);
int Cr_z_inflateReset(void* strm);
int Cr_z_inflate(void* strm, int flush);

} // extern "C"

extern "C" int inflateInit2_(void* strm, int windowBits, const char* version, int stream_size) {
	return Cr_z_inflateInit2_(strm, windowBits, version, stream_size);
}

extern "C" int inflateEnd(void* strm) {
	return Cr_z_inflateEnd(strm);
}

extern "C" int inflateReset(void* strm) {
	return Cr_z_inflateReset(strm);
}

extern "C" int inflate(void* strm, int flush) {
	return Cr_z_inflate(strm, flush);
}
