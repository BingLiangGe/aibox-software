#ifndef _AX650N_AIBOX_COMPONENT_VO_BMPOSD_H_
#define _AX650N_AIBOX_COMPONENT_VO_BMPOSD_H_

#include "yuv_handler.hpp"

/**
 *  Load bitmap. Bitmap must be single bit bmp format
 */
class BmpOSD {
public:
    BmpOSD(AX_VOID) = default;
    ~BmpOSD(AX_VOID);

    AX_U8 *LoadBmp(const AX_CHAR *pBmpFile, AX_U16 &u16w, AX_U16 &u16h, AX_U32 &u32Size);
    AX_U8 *GetString(const AX_CHAR *pNumStri, AX_U16 &u16w, AX_U16 &u16h, AX_U32 &u32Size);
    AX_VOID FreeString(AX_U8 *pStr);
    AX_BOOL FillString(const AX_CHAR *pNumStri, AX_S16 x, AX_S16 y, AX_U8 *pBmp, AX_U16 u16w, AX_U16 u16h);
    AX_BOOL FillString(const AX_CHAR *pNumStri, AX_S16 x, AX_S16 y, YuvHandler *yuvHandler, AX_U16 u16w, AX_U16 u16h, AX_U8 nScale = 1);

private:
    AX_VOID Free(AX_VOID);

private:
    AX_U8 *m_pData{nullptr};
    AX_U8 *m_pFont{nullptr};
    AX_U16 m_uWidth{0};
    AX_U16 m_uHight{0};
};

#endif // _AX650N_AIBOX_COMPONENT_VO_BMPOSD_H_
