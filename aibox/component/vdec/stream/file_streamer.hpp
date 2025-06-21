#ifndef _AX650N_AIBOX_COMPONENT_VDEC_STREAM_FILESTREAMER_H_
#define _AX650N_AIBOX_COMPONENT_VDEC_STREAM_FILESTREAMER_H_

#include "AXThread.hpp"
#include "istream_handler.hpp"
#include "nalu_lock_fifo.hpp"
extern "C" {
#include "libavcodec/avcodec.h"
#include "libavformat/avformat.h"
#include "libavcodec/bsf.h" /* ffmpeg 7.1 */
}

class FileStreamer : public StreamBaseHander {
public:
    FileStreamer(AX_VOID) = default;
    virtual ~FileStreamer(AX_VOID) = default;

    AX_BOOL Init(const STREAMER_ATTR_T &stAttr) override;
    AX_BOOL DeInit(AX_VOID) override;

    AX_BOOL Start(AX_VOID) override;
    AX_BOOL Stop(AX_VOID) override;

protected:
    AX_VOID DemuxThread(AX_VOID *pArg);
    AX_VOID DispatchThread(AX_VOID* pArg);

private:
    AX_S32 m_nDevID{0};
    AX_S32 m_nVideoIndex{-1};
    AX_BOOL m_bLoop{AX_FALSE};
    AX_BOOL m_bSyncObs{AX_FALSE};
    AVFormatContext *m_pAvFmtCtx{nullptr};
    AVBSFContext *m_pAvBSFCtx{nullptr};
    AVPacket *m_pAvPkt{nullptr};
    CAXThread m_DemuxThread;
    AX_U32 m_nMaxSendNaluIntervalMilliseconds{0};
    AX_U32 m_nForceFps{0};
    AX_U32 m_nFrmDelay{0};
    CAXThread m_DispatchThread;
    /* dispatch fifo */
    nalu_lock_fifo *m_fifo{nullptr};
    AX_BOOL m_bFrameRateControl{AX_FALSE};
};

#endif // _AX650N_AIBOX_COMPONENT_VDEC_STREAM_FILESTREAMER_H_
