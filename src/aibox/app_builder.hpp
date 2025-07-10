#ifndef _AX650N_AIBOX_APP_BUILDER_H_
#define _AX650N_AIBOX_APP_BUILDER_H_

#include "app_system.hpp"
#include "app_config.hpp"

#include "IObserver.h"
#include "dispatcher.hpp"
#include "istream_handler.hpp"
#include "transfer_helper.hpp"
#include "ax_video_decoder.hpp"
#include "axcl_video_decoder.hpp"
#include "axcl_ivps.hpp"
#include "video_output.hpp"
#include "detector.hpp"
#include "detect_observer.hpp"
#include "capture_observer.hpp"

#include <memory>
#include <string>
#include <vector>

class AppBuilder final {
public:
    AppBuilder(AX_VOID) noexcept = default;

    AX_BOOL Start(const std::string &strJson);
    AX_BOOL Stop(AX_VOID);

    AX_BOOL QueryStreamsAllEof(AX_VOID);

protected:
    AX_BOOL Init(const std::string &strJson);
    AX_BOOL DeInit(AX_VOID);

    AX_BOOL InitHost(AppConfig *pConfig);
    AX_BOOL InitDevice(AppConfig *pConfig);

    AX_BOOL InitStreamer(const STREAM_CONFIG_T& streamConfig);

    /* host */
    AX_BOOL InitHostDisplay(const DISPVO_CONFIG_T& dispVoConfig);
    AX_BOOL InitHostDispatcher(const std::string& strFontPath);
    AX_BOOL InitHostTransHelper(AX_VOID);
    AX_BOOL InitHostDecoder(const STREAM_CONFIG_T& streamConfig);
    AX_BOOL StartHost(AX_VOID);
    AX_VOID StopHost(AX_VOID);

    /* device */
    AX_BOOL InitDeviceIvps(const IVPS_CONFIG_T &tIvpsConfig);
    AX_BOOL InitDeviceDecoder(const VDEC_CONFIG_T& tVdecConfig);
    AX_BOOL InitDeviceDetector(const DETECT_CONFIG_T &tDetectConfig);
    AX_BOOL InitDeviceCapture(const CAPTURE_CONFIG_T &tCaptureConfig);
    AX_BOOL StartDevice(AX_VOID);
    AX_VOID StopDevice(AX_VOID);

protected:
    AX_S32 m_nDeviceID{0};
    AX_U32 m_nDecodeGrpCountHst{0};
    AX_U32 m_nDecodeGrpCountDev{0};
    AX_BOOL m_bEnableDetect{AX_FALSE};
    AX_BOOL m_bEnableCapture{AX_FALSE};

    AppSystem m_sys;
    std::vector<IStreamerHandlerPtr> m_arrStreamer;

    axclrtDeviceList device_list_ = {0, {0}};

    /* host */
    std::unique_ptr<AxVideoDecoder> m_vdecHost;
    std::shared_ptr<VideoOutput> m_disp;
    std::unique_ptr<TransferHelper> m_transHelper;
    std::vector<std::unique_ptr<Dispatcher>> m_arrDispatcher;
    IObserverUniquePtr m_dispObserver;
    std::vector<IObserverUniquePtr> m_arrDispatchObserver;

    /* device */
    std::unique_ptr<AxclVideoDecoder> m_vdecDevice;
    std::unique_ptr<Detector> m_detector;
    std::unique_ptr<Capture> m_capture;
    IObserverUniquePtr m_detectorObserver;
    IObserverUniquePtr m_captureObserver;
    std::vector<AxclIVPS*> m_vecIvps;
};

#endif // _AX650N_AIBOX_APP_BUILDER_H_
