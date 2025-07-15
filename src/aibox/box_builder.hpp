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
    AX_VOID onLogin(const std::string& account, const std::string& password);
    AX_VOID onModifyPassword(const std::string& account, const std::string& old_password, const std::string& new_password);
    AX_VOID onLogout();

    AX_VOID onBoxGetStatus();
    AX_VOID onBoxGetVersion();
    AX_VOID onBoxRestartService();
    AX_VOID onBoxAppInstall();
    AX_VOID onBoxFirmwareInstall();
    AX_VOID onBoxReboot();
    AX_VOID onBoxSyncSystemTime();

    AX_VOID onDeviceGetList();
    AX_VOID onDeviceAdd();
    AX_VOID onDeviceUpdate();
    AX_VOID onDeviceRemove();

    AX_VOID onDeviceGetMessageList();
    AX_VOID onDeviceRemoveMessage();
    
    AX_VOID onDeviceStart();
    AX_VOID onDeviceStop();

    AX_VOID onCreateFaceFolder();
    AX_VOID onUpdateFaceFolder();
    AX_VOID onRemoveFaceFolder();
    AX_VOID onGetFaceFolderList();

    AX_VOID onCreateFace();
    AX_VOID onUpdateFace();
    AX_VOID onRemoveFace();
    AX_VOID onGetFaceList();

protected:
    CBoxAppSys m_sys;
    AX_U32 m_nDecodeGrpCount{0};
    std::unique_ptr<CVideoDecoder> m_vdec;
    std::unique_ptr<CDetector> m_detect;
    IObserverUniquePtr m_detectObserver;
    std::vector<IStreamerHandlerPtr> m_arrStreamer;
    std::vector<std::unique_ptr<CStreamRecorder>> m_sataWritter;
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

#if defined(__RECORD_VB_TIMESTAMP__)
    std::vector<AX_MOD_INFO_T> m_arrTimestampMods;
#endif
};
