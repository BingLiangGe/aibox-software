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
#include <map>
#include <string>
#include "AXSingleton.h"

/**
 * @brief
 *
 */
class CTaskManager : public CAXSingleton<CTaskManager> {
    friend class CAXSingleton<CTaskManager>;

public:
    AX_VOID MapChannelIDToTaskID(AX_U32 nChn, std::string task_id) {
        m_mapTask[nChn] = task_id;
    }

    AX_VOID UnMapChannelIDToTaskID(AX_U32 nChn) {
        m_mapTask.erase(nChn);
    }

    std::string GetTaskIDFromeChannelID(AX_U32 nChn) const {
        auto it = m_mapTask.find(nChn);
        if (it == m_mapTask.end()) return "";
        return it->second;
    }

private:
    CTaskManager(AX_VOID) = default;
    virtual ~CTaskManager(AX_VOID) = default;

private:
    std::map<AX_U32, std::string> m_mapTask; 
};
