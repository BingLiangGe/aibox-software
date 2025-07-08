#ifndef _AX650N_AIBOX_COMPONENT_POOL_AXPOOLMANAGER_H_
#define _AX650N_AIBOX_COMPONENT_POOL_AXPOOLMANAGER_H_

#include <string.h>
#include <map>
#include <mutex>
#include <vector>

#include "ax_singleton.h"
#include "ax_pool_type.h"

#define DEFAULT_META_SIZE (4096)

class AXPoolManager : public AXSingleton<AXPoolManager> {
    friend class AXSingleton<AXPoolManager>;

public:
    /* Add block to common pool */
    AX_BOOL AddBlockToFloorPlan(AX_U32 nBlkSize, AX_U32 nBlkCount);
    AX_VOID ClearFloorPlan();

    /* Create and destory common pool */
    AX_BOOL CreateFloorPlan(AX_U32 nMetaSize = DEFAULT_META_SIZE, AX_POOL_CACHE_MODE_E eCacheMode = POOL_CACHE_MODE_NONCACHE,
                            AX_BOOL bMergeMode = AX_FALSE);

    /**
     * @brief Create a private pool and push back m_arrPools
     * @note
     *   1. Recommend to destory pools at last by DestoryAllPools
     *   2. DestoryPool is not recommended to avoid pool fragment
     */
    AX_POOL CreatePool(const AX_POOL_CONFIG_T& stPoolCfg);
    AX_BOOL DestoryPool(AX_POOL& pool);

    /**
     * @brief Destory all pools including private and common pool
     */
    AX_BOOL DestoryAllPools();

private:
    AXPoolManager() noexcept = default;
    virtual ~AXPoolManager() = default;

private:
    std::map<AX_U32 /* blkSize */, AX_POOL_CONFIG_T> m_mapFloorPool;
    std::vector<AX_POOL> m_arrPools;
    std::mutex m_mtx;
};

#endif // _AX650N_AIBOX_COMPONENT_POOL_AXPOOLMANAGER_H_
