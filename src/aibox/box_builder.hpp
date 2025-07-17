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
#include "box_app_sys.hpp"
#include "box_config.hpp"
#include "box_recorder.hpp"
#include "detector.hpp"
#include "dispatcher.hpp"
#include "IObserver.h"
#include "IStreamHandler.hpp"
#include "stream_recorder.hpp"
#include "VideoDecoder.hpp"
#include "Vo.hpp"
#include "Linker.hpp"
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

    AX_BOOL InitStreamer(const STREAM_CONFIG_T& streamConfig);
    AX_BOOL InitDisplay(AX_DISPDEV_TYPE enDispDev, DISPVO_CONFIG_T& dispVoConfig, AX_U32 nChnCount);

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

    AX_VOID onDeviceGetList(const std::string& type);
    AX_VOID onDeviceAdd(const std::string& type);
    AX_VOID onDeviceUpdate(const std::string& type);
    AX_VOID onDeviceRemove(const std::string& type);

    AX_VOID onDeviceGetMessageList(const std::string& type);
    AX_VOID onDeviceRemoveMessage(const std::string& type);
    
    AX_VOID onDeviceStart(const std::string& type);
    AX_VOID onDeviceStop(const std::string& type);

    AX_VOID onCreateFaceFolder(const std::string& type);
    AX_VOID onUpdateFaceFolder(const std::string& type);
    AX_VOID onRemoveFaceFolder(const std::string& type);
    AX_VOID onGetFaceFolderList(const std::string& type);

    AX_VOID onCreateFace(const std::string& type);
    AX_VOID onUpdateFace(const std::string& type);
    AX_VOID onRemoveFace(const std::string& type);
    AX_VOID onGetFaceList(const std::string& type);

protected:
    CBoxAppSys m_sys;
    AX_U32 m_nDecodeGrpCount{0};
    std::unique_ptr<CDetector> m_detect;
    IObserverUniquePtr m_detectObserver;
    std::vector<IStreamerHandlerPtr> m_arrStreamer;
    std::vector<std::unique_ptr<CStreamRecorder>> m_sataWritter;
    std::vector<std::unique_ptr<CVideoDecoder>> m_arrDecoder;
    std::unique_ptr<CBoxRecorder> m_dispRecorder;

    std::vector<std::unique_ptr<CDispatcher>> m_arrDispatcher;
    std::vector<IObserverUniquePtr> m_arrDispatchObserver;

    // primary
    std::unique_ptr<CVo> m_disp;
    IObserverUniquePtr m_dispObserver;

    // secondary
    std::unique_ptr<CVo> m_dispSecondary;
    IObserverUniquePtr m_dispObserverSecondary;

    CLinker m_linker;

    bool is_login_{false};
    SdkCallback callback_{nullptr};

#if defined(__RECORD_VB_TIMESTAMP__)
    std::vector<AX_MOD_INFO_T> m_arrTimestampMods;
#endif
};
