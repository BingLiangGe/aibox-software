#ifndef _LOONG_RTC_SDK_H_
#define _LOONG_RTC_SDK_H_

#pragma once

#include <cstdint>

#if defined(_WIN32) || defined(__CYGWIN__)
  #ifdef BUILDING_DLL
    #define LOONG_RTC_SDK_API __declspec(dllexport)
  #else
    #define LOONG_RTC_SDK_API __declspec(dllimport)
  #endif
#else  // Linux/macOS
  #if __GNUC__ >= 4
    #define LOONG_RTC_SDK_API __attribute__((visibility("default")))
  #else
    #define LOONG_RTC_SDK_API
  #endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

///////////////////////////////////////////////////////////////////////////////////////////////

typedef struct __SdkConfig {
  char uid[64];
} SdkConfig, *PSdkConfig;

typedef struct __SdkFrame {
    // Id of the frame
    unsigned int index;
    // The decoding timestamp of the frame in 100ns precision
    unsigned long long decodingTs;
    // The presentation timestamp of the frame in 100ns precision
    unsigned long long presentationTs;
    unsigned int size;
    unsigned char *frameData;
} SdkFrame, *PSdkFrame;

typedef struct __SdkCallback {
    void (*OnMessage)(const char* type, const uint8_t* data, const uint32_t size, void* pContext, bool online);
} SdkCallback, *PSdkCallback;

///////////////////////////////////////////////////////////////////////////////////////////////

LOONG_RTC_SDK_API bool SdkInit(PSdkConfig pConfig, PSdkCallback pCallback, void* pContext);
LOONG_RTC_SDK_API bool SdkDispose();

LOONG_RTC_SDK_API void SdkEnableOnlineServer(bool enable);

LOONG_RTC_SDK_API bool SdkAddDevice(const char* uid);
LOONG_RTC_SDK_API bool SdkRemoveDevice(const char* uid);
LOONG_RTC_SDK_API void SdkGetDeviceIds(const char*** uids, int32_t* count);

LOONG_RTC_SDK_API void SdkWriteVideoFrame(const char* uid, PSdkFrame frame);
LOONG_RTC_SDK_API void SdkWriteAudioFrame(const char* uid, PSdkFrame frame);

LOONG_RTC_SDK_API void SdkSendMessage(const char* type, const char* msg, int32_t code, const char* data, bool online = false);
LOONG_RTC_SDK_API void SdkSendBinaryMessage(const char* type, const char* msg, int32_t code, const uint8_t* data, const uint32_t size, bool online = false);

///////////////////////////////////////////////////////////////////////////////////////////////

#ifdef __cplusplus
}
#endif

#endif // _LOONG_RTC_SDK_H_