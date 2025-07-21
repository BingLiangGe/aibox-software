#ifndef _AX_LOONG_TYPE_H_
#define _AX_LOONG_TYPE_H_

#include <cstdint>

#include "ax_global_type.h"

#ifdef __cplusplus
extern "C" {
#endif

/// @brief pipeline type
typedef enum aiLOONG_PPL_E {
    AI_LOONG_PPL_BODY = 1,           /* body detection pipeline */
    AI_LOONG_PPL_POSE,               /* pose detection pipeline */
    AI_LOONG_PPL_FH,                 /* facehuman detection pipeline */
    AI_LOONG_PPL_HVCFP,              /* hvcfp detection pipeline */
    AI_LOONG_PPL_FACE_FEATURE,       /* face feature detection pipeline */
    AI_LOONG_PPL_MAX,
} AI_LOONG_PPL_E;

/// @brief npu type
typedef enum aiLOONG_NPU_TYPE_E {
    AI_LOONG_NPU_DEFAULT = 0,        /* running under default NPU according to system */
    AI_LOONG_STD_VNPU_1 = (1 << 0),  /* running under STD VNPU1 */
    AI_LOONG_STD_VNPU_2 = (1 << 1),  /* running under STD VNPU2 */
    AI_LOONG_STD_VNPU_3 = (1 << 2),  /* running under STD VNPU3 */
    AI_LOONG_BL_VNPU_1 = (1 << 3),   /* running under BIG-LITTLE VNPU1 */
    AI_LOONG_BL_VNPU_2 = (1 << 4)    /* running under BIG-LITTLE VNPU2 */
} AI_LOONG_NPU_TYPE_E;

/// @brief init parameter struct
typedef struct aiLOONG_INIT_PARAM_T {
    const char *pStrModelDeploymentPath;
} AI_LOONG_INIT_PARAM_T;

/// @brief rect struct
typedef struct aiLOONG_RECT_T {
    float fX;
    float fY;
    float fW;
    float fH;
} AI_LOONG_RECT_T;

/// @brief point struct
typedef struct aiLOONG_POINT_T {
    float fX;
    float fY;
} AI_LOONG_POINT_T;

/// @brief point set struct
typedef struct aiLOONG_LOONG_SET_S {
    const char *pstrObjectCategory;
    AI_LOONG_POINT_T stPoint;
    float fConfidence;
} AI_LOONG_POINT_SET_S;

/// @brief meta info struct
typedef struct aiLOONG_META_INFO_T {
    char *pstrType;
    char *pstrValue;
} AI_LOONG_META_INFO_T;

/// @brief config item struct
typedef struct aiLOONG_CONFIG_ITEM_T {
    char *pstrType;
    void *pstrValue;
    uint32_t nValueSize;
} AI_LOONG_CONFIG_ITEM_T;

/// @brief config struct
typedef struct aiLOONG_CONFIG_T {
    uint32_t nSize;
    AI_LOONG_CONFIG_ITEM_T *pstItems;
} AI_LOONG_CONFIG_T;

/// @brief handle parameter struct
typedef struct aiLOONG_HANDLE_PARAM_T {
    AI_LOONG_PPL_E ePPL;
    uint32_t nWidth;
    uint32_t nHeight;
    uint32_t nFrameDepth;
    uint32_t nFrameCacheDepth;
    uint32_t nIoDepth;
    uint32_t nNpuType;
    AI_LOONG_CONFIG_T stConfig;
} AI_LOONG_HANDLE_PARAM_T;

/// @brief feature item struct
typedef struct aiLOONG_FEATURE_ITEM_T {
    char *pstrType;
    void *pstrValue;
    uint32_t nValueSize;
} AI_LOONG_FEATURE_ITEM_T;

/// @brief tract status
typedef enum aiLOONG_TRACK_STATUS_E {
    AI_LOONG_TRACK_STATUS_NEW,
    AI_LOONG_TRACK_STATUS_UPDATE,
    AI_LOONG_TRACK_STATUS_DIE,
    AI_LOONG_TRACK_STATUS_SELECT,
    AI_LOONG_TRACK_STATUS_MAX,
} AI_LOONG_TRACK_STATUS_E;

/// @brief crop frame struct
typedef struct aiLOONG_CROP_FRAME_T {
    uint64_t nFrameId;
    uint8_t *pFrameData;
    uint32_t nFrameDataSize;
    uint32_t nFrameWidth;
    uint32_t nFrameHeight;
} AI_LOONG_CROP_FRAME_T;

/// @brief pose blur config
typedef struct aiLOONG_POSE_BLUR_T {
    float fPitch;
    float fYaw;
    float fRoll;
    float fBlur; // 0 - 1
} AI_LOONG_POSE_BLUR_T;

/// @brief object item struct
typedef struct axLOONG_OBJECT_ITEM_T {
    const char *pstrObjectCategory;
    AI_LOONG_RECT_T stRect;
    uint64_t nFrameId;
    uint64_t nTrackId;
    AI_LOONG_TRACK_STATUS_E eTrackState;
    float fConfidence;
    AI_LOONG_POSE_BLUR_T stFacePostBlur;
    bool bCropFrame;
    AI_LOONG_CROP_FRAME_T stCropFrame;
    bool bPanoraFrame;
    AI_LOONG_CROP_FRAME_T stPanoraFrame;
    uint8_t nPointSetSize;
    AI_LOONG_POINT_SET_S *pstPointSet;
    uint8_t nFeatureSize;
    AI_LOONG_FEATURE_ITEM_T *pstFeatureItem;
    uint32_t nMetaInfoSize;
    AI_LOONG_META_INFO_T *pstMetaInfo;
} AI_LOONG_OBJECT_ITEM_T;

typedef struct aiLOONG_FRAME_CACHE_LIST_T {
    uint64_t nFrameId;
    uint32_t nStreamId;
} AI_LOONG_FRAME_CACHE_LIST_T;

/// @brief result struct
typedef struct aiLOONG_RESULT_T {
    uint64_t nFrameId;
    uint32_t nStreamId;
    uint32_t nOriginalWidth;
    uint32_t nOriginalHeight;
    uint32_t nObjectSize;
    AI_LOONG_OBJECT_ITEM_T *pstObjectItems;
    uint32_t nCacheListSize;
    AI_LOONG_FRAME_CACHE_LIST_T *pstCacheList;
    void *pUserData;
    void *pPrivate;
} AI_LOONG_RESULT_T;

/// @brief frame struct
typedef struct aiLOONG_FRAME_T {
    uint64_t nFrameId;
    uint32_t nStreamId;
    AX_VIDEO_FRAME_T stFrame;
    void *pUserData;
} AI_LOONG_FRAME_T;

/// @brief ppl config struct
typedef struct aiLOONG_PPL_CONFIG_T {
    AI_LOONG_PPL_E ePPL;
    char *pstrPPLConfigKey;
} AI_LOONG_PPL_CONFIG_T;

/// @brief capability struct
typedef struct aiLOONG_CAPABILITY_T {
    uint32_t nPPLConfigSize;
    AI_LOONG_PPL_CONFIG_T *pstPPLConfig;
    uint32_t nMetaInfoSize;
    AI_LOONG_META_INFO_T *pstMetaInfo;
    void *pPrivate;
} AI_LOONG_CAPABILITY_T;

/// @brief version info struct
typedef struct aiLOONG_VERSION_INFO_T {
    char *pstrVersion;
    uint32_t nMetaInfoSize;
    AI_LOONG_META_INFO_T *pstMetaInfo;
    void *pPrivate;
} AI_LOONG_VERSION_INFO_T;

/// @brief handle definition
typedef void *AI_LOONG_HANDLE;

/// @brief callback definition
typedef void (*AI_LOONG_RESULT_CALLBACK_FUNC)(AI_LOONG_HANDLE pHandle, AI_LOONG_RESULT_T *pstResult, void *pUserData);

/* begin of config param */
/// @brief Common Threshold Config
typedef struct aiLOONG_COMMON_THRESHOLD_CONFIG_T {
    float fValue;
} AI_LOONG_COMMON_THRESHOLD_CONFIG_T;
// cmd: "body_max_target_count", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *
// cmd: "vehicle_max_target_count", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *
// cmd: "cycle_max_target_count", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *
// cmd: "body_confidence", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *
// cmd: "face_confidence", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *
// cmd: "vehicle_confidence", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *
// cmd: "cycle_confidence", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *
// cmd: "plate_confidence", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *
// cmd: "crop_encoder_qpLevel", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *
// cmd: "push_bind_enable", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_S *
// cmd: "track_disable", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *
// cmd: "push_disable", value_type: AX_LOONG_COMMON_THRESHOLD_CONFIG_T *

/// @brief object size filter config
typedef struct aiLOONG_OBJECT_SIZE_FILTER_CONFIG_T {
    uint32_t nWidth;
    uint32_t nHeight;
} AI_LOONG_OBJECT_SIZE_FILTER_CONFIG_T;
// cmd: "body_min_size", value_type: AX_LOONG_OBJECT_SIZE_FILTER_CONFIG_T *
// cmd: "face_min_size", value_type: AX_LOONG_OBJECT_SIZE_FILTER_CONFIG_T *
// cmd: "vehicle_min_size", value_type: AX_LOONG_OBJECT_SIZE_FILTER_CONFIG_T *
// cmd: "cycle_min_size", value_type: AX_LOONG_OBJECT_SIZE_FILTER_CONFIG_T *
// cmd: "plate_min_size", value_type: AX_LOONG_OBJECT_SIZE_FILTER_CONFIG_T *

/// @brief config target item
typedef struct aiLOONG_TARGET_ITEMG_T {
    const char *pstrObjectCategory;
} AI_LOONG_TARGET_ITEM_T;

/// @brief config object target
typedef struct aiLOONG_TARGET_CONFIG_T {
    uint32_t nSize;
    AI_LOONG_TARGET_ITEM_T *pstItems;
} AI_LOONG_TARGET_CONFIG_T;
// cmd:"target_config", value_type: AX_LOONG_TARGET_CONFIG_T *

typedef enum aiLOONG_ANALYZER_ATTR_E {
    AI_LOONG_ANALYZER_ATTR_NONE = 0,
    AI_LOONG_ANALYZER_ATTR_FACE_FEATURE,
    AI_LOONG_ANALYZER_ATTR_FACE_ATTRIBUTE,
    AI_LOONG_ANALYZER_ATTR_PLATE_ATTRIBUTE,
    AI_LOONG_ANALYZER_ATTR_MAX,
} AI_LOONG_ANALYZER_ATTR_E;

/// @brief config target attribute analyzer
typedef struct aiLOONG_ANALYZER_CONFIG_T {
    uint32_t nSize;
    AI_LOONG_ANALYZER_ATTR_E *peItems;
} AI_LOONG_ANALYZER_CONFIG_T;
// cmd:"analyzer_attr_config", value_type: AX_LOONG_ATTR_FILTER_CONFIG_T *

/// @brief roi config
typedef struct aiLOONG_ROI_CONFIG_T {
    bool bEnable;
    AI_LOONG_RECT_T stRect;
} AI_LOONG_ROI_CONFIG_T;
// cmd:"detect_roi", value_type: AX_LOONG_ROI_CONFIG_T*

/// @brief push mode
typedef enum aiLOONG_PUSH_MODE_E {
    AI_LOONG_PUSH_MODE_FAST = 1,
    AI_LOONG_PUSH_MODE_INTERVAL,
    AI_LOONG_PUSH_MODE_BEST,
    AI_LOONG_PUSH_MODE_MAX
} AI_LOONG_PUSH_MODE_E;

/// @brief push config
typedef struct aiLOONG_PUSH_STRATEGY_T {
    AI_LOONG_PUSH_MODE_E ePushMode;
    uint32_t nIntervalTimes;      // only for AX_LOONG_PUSH_MODE_INTERVAL or AX_LOONG_PUSH_MODE_FAST
    uint32_t nPushCounts;         // only for AX_LOONG_PUSH_MODE_INTERVAL or AX_LOONG_PUSH_MODE_FAST
    bool bPushSameFrame;       // AX_FALSE: push cross frame; AX_TRUE: push same frame
} AI_LOONG_PUSH_STRATEGY_T;
// cmd: "push_strategy", value_type: AX_LOONG_ROI_CONFIG_T *

/// @brief Crop encoder threshold config
typedef struct aiLOONG_CROP_ENCODER_THRESHOLD_CONFIG_T {
    float fScaleLeft;
    float fScaleRight;
    float fScaleTop;
    float fScaleBottom;
} AI_LOONG_CROP_ENCODER_THRESHOLD_CONFIG_T;
// cmd:"crop_encoder",  value_type: AX_LOONG_CROP_ENCODER_THRESHOLD_CONFIG_T *

/// @brief Reszie panorama config
typedef struct aiLOONG_RESIZE_CONFIG_T {
    float fW;
    float fH;
} AI_LOONG_RESIZE_CONFIG_T;
// cmd:"resize_panorama_encoder_config",  value_type: AX_LOONG_RESIZE_CONFIG *

/// @brief push panorama config
typedef struct aiLOONG_PUSH_PANORAMA_CONFIG_T {
    bool bEnable;
    uint32_t nQuality;
} AI_LOONG_PUSH_PANORAMA_CONFIG_T;
// cmd:"push_panorama",  value_type: AX_LOONG_PUSH_PANORAMA_CONFIG_T *

/// @brief face attr filter config
typedef struct aiLOONG_FACE_ATTR_FILTER_CONFIG_T {
    uint32_t nWidth;
    uint32_t nHeight;
    AI_LOONG_POSE_BLUR_T stPoseblur;
} AI_LOONG_FACE_ATTR_FILTER_CONFIG_T;

/// @brief common attr filter config
typedef struct aiLOONG_COMMON_ATTR_FILTER_CONFIG_T {
    float fQuality; // 0 - 1
} AI_LOONG_COMMON_ATTR_FILTER_CONFIG_T;

/// @brief attr filter config
typedef struct aiLOONG_ATTR_FILTER_CONFIG_T {
    union {
        AI_LOONG_FACE_ATTR_FILTER_CONFIG_T stFaceAttrFilterConfig;      // face
        AI_LOONG_COMMON_ATTR_FILTER_CONFIG_T stCommonAttrFilterConfig;  // body,vehicle,cycle,plate
    };
} AI_LOONG_ATTR_FILTER_CONFIG_T;
// cmd:"push_quality_face", value_type: AX_LOONG_ATTR_FILTER_CONFIG_T *
// cmd:"push_quality_body", value_type: AX_LOONG_ATTR_FILTER_CONFIG_T *
// cmd:"push_quality_vehicle", value_type: AX_LOONG_ATTR_FILTER_CONFIG_T *
// cmd:"push_quality_cycle", value_type: AX_LOONG_ATTR_FILTER_CONFIG_T *
// cmd:"push_quality_plate", value_type: AX_LOONG_ATTR_FILTER_CONFIG_T *

/* end of config param */

/* begin of search */

/// @brief search: group feature param
typedef struct aiLOONG_SEARCH_FEATURE_PARAM_T {
    uint32_t nBatchSize;
    uint64_t* pObjectIds;    // 1 dimensional[batch_size] continuous storage
    uint8_t* pFeatures;       // 1 dimensional[batch_size*feature_size] continuous storage
    void **ppObjectInfos;    // 1 dimensional[batch_size] continuous storage // 'object_infos' can be null
} AI_LOONG_SEARCH_FEATURE_PARAM_T;

/// @brief search: group insert feature param
typedef struct aiLOONG_SEARCH_PARAM_T {
    uint32_t nBatchSize;
    uint32_t nTop_k;
    uint8_t *pFeatures;    // 1 dimensional[batch_size*feature_size] continuous storage
    // If the following types are valid, the filter policy will be activated. If not, the filter
    // policy will not be performed
} AI_LOONG_SEARCH_PARAM_T;

/// @brief search: result of search
typedef struct aiLOONG_SEARCH_RESULT_T {
    uint32_t nBatchSize;      // object number of search
    uint32_t nTop_k;           // object with k highest scores in object group
    float *pfScores;          // scorces of object matching in object group
    uint64_t *pObjectIds;    // object id of object matching in object group
    void **ppObjectInfos;            // information of object matching in object group(pass-through by user)
    void *pPrivate;
} AI_LOONG_SEARCH_RESULT_T;

/* end of search */

#ifdef __cplusplus
}
#endif

#endif /* _AX_LOONG_TYPE_H_ */