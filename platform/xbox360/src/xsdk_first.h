// The xsdk headers name some types as our Windows layer does (xsdk's HANDLE is a 32-bit kernel handle). Include this
// before any Windows header: the console's versions are renamed to xsdk_*.
#pragma once
#define HANDLE xsdk_HANDLE
#define SYSTEMTIME xsdk_SYSTEMTIME
#define FILE_SHARE_READ xsdk_FILE_SHARE_READ
#define FILE_ATTRIBUTE_NORMAL xsdk_FILE_ATTRIBUTE_NORMAL
#include <xsdk/audio.h>
#include <xsdk/gpu.h>
#include <xsdk/kernel.h>
#include <xsdk/log.h>
#include <xsdk/present.h>
#include <xsdk/shader.h>
#include <xsdk/texture.h>
#include <xsdk/thread.h>
#include <xsdk/xam.h>
#undef HANDLE
#undef SYSTEMTIME
#undef FILE_SHARE_READ
#undef FILE_ATTRIBUTE_NORMAL
