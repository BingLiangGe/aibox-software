/**************************************************************************************************
 *
 * Copyright (c) 2019-2024 Axera Semiconductor Co., Ltd. All Rights Reserved.
 *
 * This source file is the property of Axera Semiconductor Co., Ltd. and
 * may not be copied or distributed in any isomorphic form without the prior
 * written consent of Axera Semiconductor Co., Ltd.
 *
 **************************************************************************************************/

#pragma once
#include <memory>
#include <string>
#include <vector>
#include <map>
#include "box_app_sys.hpp"
#include "box_config.hpp"
#include "box_recorder.hpp"
#include "detector.hpp"
#include "dispatcher.hpp"
#include "IObserver.h"
#include "IStreamHandler.hpp"
#include "stream_recorder.hpp"
#include "VideoDecoder.hpp"
#include "VideoEncoder.h"
#include "VencObserver.h"
#include "JpegEncoder.h"
#include "Vo.hpp"
#include "Linker.hpp"
#include "database.hpp"
#include "loong_rtc_sdk.h"

using namespace boxconf;

enum class AX_DISPDEV_TYPE {
    PRIMARY = 0,
    SECONDARY = 1,
};

class CBoxBuilder final {
public:
    CBoxBuilder(AX_VOID) noexcept = default;

    AX_BOOL Start(AX_VOID);
    AX_BOOL StopAllStreams(AX_VOID);
    AX_BOOL WaitDone(AX_VOID);

    AX_BOOL QueryStreamsAllEof(AX_VOID);

protected:
    AX_BOOL Init(AX_VOID);
    AX_BOOL DeInit(AX_VOID);

    AX_BOOL InitWebrtc();
    AX_BOOL InitDatabase();

    AX_BOOL InitStreamer(const STREAM_CONFIG_T& streamConfig);
    AX_BOOL InitDisplay(AX_DISPDEV_TYPE enDispDev, DISPVO_CONFIG_T& dispVoConfig, AX_U32 nChnCount);

    AX_BOOL InitVenc(const STREAM_CONFIG_T& streamConfig);
    AX_BOOL InitJenc(const STREAM_CONFIG_T& streamConfig);

    AX_BOOL InitDispRecorder(const std::string& strRecordPath, AX_S32 nMaxRecordSize, AX_BOOL bMP4);
    AX_BOOL InitDispatcher(const string& strFontPath, AX_U32 nDispType);

    AX_BOOL InitDetector(const DETECT_CONFIG_T& detectConfig);
    AX_BOOL InitDecoder(const STREAM_CONFIG_T& streamConfig);
    AX_BOOL CheckDiskSpace(const STREAM_CONFIG_T& streamConfig);

    AX_BOOL InitFrameBuffer(AX_U32 width, AX_U32 height, AX_U8 fb);

#if defined(__RECORD_VB_TIMESTAMP__)
    AX_VOID AllocTimestampBufs(AX_VOID);
    AX_VOID FreeTimestampBufs(AX_VOID);
#endif

    AX_VOID OnSignalMessage(const char* type, const char* msg, const uint32_t size, void* context, bool online = false);

private:
    AX_VOID onLogin(const std::string& type, const std::string& account, const std::string& password);
    AX_VOID onModifyPassword(const std::string& type, const std::string& account, const std::string& old_password, const std::string& new_password);
    AX_VOID onLogout(const std::string& type);

    AX_VOID onBoxGetStatus(const std::string& type);
    AX_VOID onBoxGetVersion(const std::string& type);
    AX_VOID onBoxAppInstall(const std::string& type, const std::string& file_path);
    AX_VOID onBoxFirmwareInstall(const std::string& type, const std::string& file_path);
    AX_VOID onBoxRestartService(const std::string& type);
    AX_VOID onBoxReboot(const std::string& type);
    AX_VOID onBoxSyncSystemTime(const std::string& type, int32_t year, int32_t month, int32_t day, int32_t hour, int32_t minute, int32_t second);

    AX_VOID onDeviceGetList(const std::string& type, int32_t page, int32_t size, int32_t status, const std::string& name);
    AX_VOID onDeviceAdd(const std::string& type, const std::string& name, const std::string& describe, const std::string& rtsp_url);
    AX_VOID onDeviceUpdate(const std::string& type, const std::string& id, const std::string& name, const std::string& describe, const std::string& rtsp_url);
    AX_VOID onDeviceRemove(const std::string& type, const std::string& id);

    AX_VOID onDeviceTaskGetList(const std::string& type, int32_t page, int32_t size, int32_t status, const std::string& name);
    AX_VOID onDeviceTaskGetById(const std::string& type, const std::string& id);
    AX_VOID onDeviceTaskAdd(const std::string& type, const std::string& name, const std::string& describe, const std::string& device_id, const std::string& rtsp_url, const std::string& push_url);
    AX_VOID onDeviceTaskUpdate(const std::string& type, const std::string& id, const std::string& name, const std::string& describe, const std::string& device_id, const std::string& rtsp_url, const std::string& push_url);
    AX_VOID onDeviceTaskRemove(const std::string& type, const std::string& id);

    AX_VOID onDeviceGetMessageList(const std::string& type, int32_t page, int32_t size);
    AX_VOID onDeviceRemoveMessage(const std::string& type, const std::vector<std::string> ids);
    
    AX_VOID onDeviceStart(const std::string& type, const std::string& id);
    AX_VOID onDeviceStop(const std::string& type, const std::string& id);

    AX_VOID onCreateFaceFolder(const std::string& type);
    AX_VOID onUpdateFaceFolder(const std::string& type);
    AX_VOID onRemoveFaceFolder(const std::string& type);
    AX_VOID onGetFaceFolderList(const std::string& type);

    AX_VOID onCreateFace(const std::string& type);
    AX_VOID onUpdateFace(const std::string& type);
    AX_VOID onRemoveFace(const std::string& type);
    AX_VOID onGetFaceList(const std::string& type);

    AX_VOID onGetNetworkConfig(const std::string& type);
    AX_VOID onSetNetworkConfig(const std::string& type, const std::string& interface, const std::string& ip, const std::string& netmask, const std::string& gateway, const std::vector<std::string>& dns_servers);

    AX_BOOL startStream(AX_S32 id, const std::string url);
    AX_BOOL stopStream(AX_S32 id);

    AX_S32 getFreeTaskID();
    AX_S32 getFreeDeviceID();
    AX_BOOL checkRtspUrl(const std::string& url);
    AX_VOID updateTaskStatus(const std::string& id, int32_t status);

protected:
    CBoxAppSys m_sys;
    AX_U32 m_currDeviceCount{0};
    AX_POOL m_pool[32] = {AX_INVALID_POOLID};
    std::map<AX_S32, DEVICE_ITEM_T> m_mapDevice;
    std::map<AX_S32, DEVICE_TASK_ITEM_T> m_mapTask;
    
    std::unique_ptr<CBoxRecorder> m_dispRecorder;
    std::unique_ptr<CJpegEncoder> m_jpegEncoder;

    std::map<AX_S32, IStreamerHandlerPtr> m_mapStreamer;
    std::map<AX_S32, std::unique_ptr<CVideoDecoder>> m_mapVDecoder;
    std::map<AX_S32, std::unique_ptr<CStreamRecorder>> m_mapSataWritter;
    std::map<AX_S32, std::unique_ptr<CDispatcher>> m_mapDispatcher;
    std::map<AX_S32, std::unique_ptr<CVideoEncoder>> m_mapVEncoder;
    std::map<AX_S32, std::unique_ptr<CDetector>> m_mapDetect;

    std::map<AX_S32, IObserverUniquePtr> m_mapDispatchObserver;
    std::map<AX_S32, std::unique_ptr<IObserver>> m_mapVencObserver;
    std::map<AX_S32, std::unique_ptr<IObserver>> m_mapRtspObserver;
    std::map<AX_S32, IObserverUniquePtr> m_mapDetectObserver;

    // primary
    std::unique_ptr<CVo> m_disp;
    IObserverUniquePtr m_dispObserver;

    // secondary
    std::unique_ptr<CVo> m_dispSecondary;
    IObserverUniquePtr m_dispObserverSecondary;

    CLinker m_linker;

    bool m_isLogin{false};
    SdkCallback m_rtcCallback{nullptr};

#if defined(__RECORD_VB_TIMESTAMP__)
    std::vector<AX_MOD_INFO_T> m_arrTimestampMods;
#endif
};
