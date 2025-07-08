#ifndef _AX650N_AIBOX_COMPONENT_RTSP_AXLIVESEVERMEDIASESSION_H_
#define _AX650N_AIBOX_COMPONENT_RTSP_AXLIVESEVERMEDIASESSION_H_

#include "ax_global_type.h"
#include "ax_framed_source.h"

#include "OnDemandServerMediaSubsession.hh"
#include "liveMedia.hh"

#include <pthread.h>
#include <queue>

class AXLiveServerMediaSession : public OnDemandServerMediaSubsession {
public:
    static AXLiveServerMediaSession* createNewVideo(UsageEnvironment& env, bool reuseFirstSource, AX_PAYLOAD_TYPE_E ePt = PT_H264, AX_U32 nMaxFrmSize = 700000, AX_U32 nBitRate = 48000);
    static AXLiveServerMediaSession* createNewAudio(UsageEnvironment& env, bool reuseFirstSource, AX_PAYLOAD_TYPE_E ePt = PT_AAC, AX_U32 nMaxFrmSize = 8192, AX_U32 nBitRate = 48000, AX_U32 nSampleRate = 16000, AX_U8 nChnCnt = 1, AX_S32 nAOT = 1);
    void checkForAuxSDPLine1();
    void afterPlayingDummy1();
    void SendNalu(AX_U8 nChn, const AX_U8* pBuf, AX_U32 nLen, AX_U64 nPts = 0, AX_BOOL bIFrame = AX_FALSE);

protected:
    AXLiveServerMediaSession(UsageEnvironment& env, bool reuseFirstSource, AX_PAYLOAD_TYPE_E ePt, AX_U32 nMaxFrmSize, AX_U32 nBitRate, AX_U32 nSampleRate, AX_U8 nChnCnt, AX_S32 nAOT);
    virtual ~AXLiveServerMediaSession(void);
    void setDoneFlag() {
        fDoneFlag = ~0;
    }

protected:
    virtual char const* getAuxSDPLine(RTPSink* rtpSink, FramedSource* inputSource);
    virtual FramedSource* createNewStreamSource(unsigned clientSessionId, unsigned& estBitrate);
    virtual RTPSink* createNewRTPSink(Groupsock* rtpGroupsock, unsigned char rtpPayloadTypeIfDynamic, FramedSource* inputSource);
    virtual void closeStreamSource(FramedSource* inputSource);
    virtual char const* sdpLines();

private:
    AX_PAYLOAD_TYPE_E m_ePt{PT_H264};
    AX_U32 m_nMaxFrmBuffSize;
    AX_U32 m_nSampleRate;
    AX_U32 m_nBitRate;
    AX_U32 m_nChnCnt;
    AX_U32 m_nAOT;
    char* fAuxSDPLine;
    char fDoneFlag;
    RTPSink* fDummySink;
    AXFramedSource* m_pSource;
    pthread_spinlock_t m_tLock;
};

#endif // _AX650N_AIBOX_COMPONENT_RTSP_AXLIVESEVERMEDIASESSION_H_
