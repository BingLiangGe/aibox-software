#include "ai_loong_api.h"

#include "ax_engine_api.h"
#include "utilities/file.hpp"

#include <map>
#include <string>
#include <vector>

std::string model_deployment_path_ = "";

typedef struct aiLOONG_HANDLE_INFO_T {
    AI_LOONG_RESULT_CALLBACK_FUNC callback;
    void *user_data;
} AI_LOONG_HANDLE_INFO_T;

std::map<AI_LOONG_HANDLE, AI_LOONG_HANDLE_INFO_T> handle_info_map_;

int32_t AI_LOONG_Init(const AI_LOONG_INIT_PARAM_T *pstParam) {
    model_deployment_path_ = pstParam->pStrModelDeploymentPath;
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_DeInit() {
    for (auto &m : handle_info_map_) {
        AX_ENGINE_DestroyHandle(m.first);
    }
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_Create(const AI_LOONG_HANDLE_PARAM_T *pstParam, AI_LOONG_HANDLE *pHandle) {
    if (model_deployment_path_ == "") {
        return AI_ERR_LOONG_NOT_INIT;
    }

    std::vector<char> model_buffer;
    if (!utilities::read_file(model_deployment_path_, model_buffer)) {
        fprintf(stderr, "Read Run-Joint model(%s) file failed.\n", model_deployment_path_.c_str());
        return AI_ERR_LOONG_ILLEGAL_PARAM;
    }

    auto ret = AX_ENGINE_CreateHandle(pHandle, model_buffer.data(), model_buffer.size());
    if (AI_LOONG_SUCC != ret) {
        AX_ENGINE_DestroyHandle(*pHandle);
        return AI_ERR_LOONG_ILLEGAL_PARAM;
    }

    ret = AX_ENGINE_CreateContext(*pHandle);
    if (AI_LOONG_SUCC != ret) {
        AX_ENGINE_DestroyHandle(*pHandle);
        return AI_ERR_LOONG_ILLEGAL_PARAM;
    }

    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_Destroy(AI_LOONG_HANDLE handle) {
    return AX_ENGINE_DestroyHandle(handle);
}

int32_t AI_LOONG_RegisterResultCallback(AI_LOONG_HANDLE handle, AI_LOONG_RESULT_CALLBACK_FUNC callback, void *pUserData) {
    AI_LOONG_HANDLE_INFO_T info;
    info.callback = callback;
    info.user_data = pUserData;

    handle_info_map_.emplace(handle, info);

    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_SendFrame(AI_LOONG_HANDLE handle, const AI_LOONG_FRAME_T *pstFrame, int32_t nTimeout) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_GetResult(AI_LOONG_HANDLE handle, AI_LOONG_RESULT_T **ppstResult, int32_t nTimeout) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_Release(void *p) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_GetCapability(const AI_LOONG_CAPABILITY_T **ppstCapability) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_GetVersion(const AI_LOONG_VERSION_INFO_T **ppstVersion) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_GetConfig(AI_LOONG_HANDLE handle, const AI_LOONG_CONFIG_T **ppstConfig) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_SetConfig(AI_LOONG_HANDLE handle, const AI_LOONG_CONFIG_T *pstConfig) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_Search_Init() {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_Search_DeInit() {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_Search_Create(uint64_t nGroupId) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_Search_Destroy(uint64_t nGroupId) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_Search_InsertFeature(uint64_t nGroupId, AI_LOONG_SEARCH_FEATURE_PARAM_T *pstParam) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_Search_DeleteFeature(uint64_t nGroupId, uint64_t nObjectId, void **ppInfo) {
    return AI_LOONG_SUCC;
}

int32_t AI_LOONG_Search(uint64_t nGroupId, AI_LOONG_SEARCH_PARAM_T *pstParam, AI_LOONG_SEARCH_RESULT_T **ppstResult) {
    return AI_LOONG_SUCC;
}
