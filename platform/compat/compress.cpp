// The Windows Compression API the replays use. Data is stored as is: it is written and read by this same build.
#include "ExplorerCompression.h"
extern "C" {
static int handle;
BOOL CreateCompressor(DWORD, void*, COMPRESSOR_HANDLE* out) { *out = &handle; return TRUE; }
BOOL CreateDecompressor(DWORD, void*, DECOMPRESSOR_HANDLE* out) { *out = &handle; return TRUE; }
BOOL Compress(COMPRESSOR_HANDLE, const void* in, SIZE_T size, void* out, SIZE_T capacity, SIZE_T* used) {
    *used = size; if (capacity < size || !out) return FALSE; std::memcpy(out, in, size); return TRUE;
}
BOOL Decompress(DECOMPRESSOR_HANDLE, const void* in, SIZE_T size, void* out, SIZE_T capacity, SIZE_T* used) {
    *used = size; if (capacity < size || !out) return FALSE; std::memcpy(out, in, size); return TRUE;
}
BOOL CloseCompressor(COMPRESSOR_HANDLE) { return TRUE; }
BOOL CloseDecompressor(DECOMPRESSOR_HANDLE) { return TRUE; }
}
