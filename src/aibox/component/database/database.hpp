#ifndef _AX650N_AIBOX_COMPONENT_DATABASE_DATABASE_H_
#define _AX650N_AIBOX_COMPONENT_DATABASE_DATABASE_H_

#include "ax_singleton.h"

#include "sqlite3.h"

#include <vector>
#include <string>

typedef struct {
    std::string channel_id;
    std::string channel_name;
    std::string channel_rtsp_url;
    std::string create_time;
    std::string update_time;
} CHANNEL_ITEM_T;

/**
 * @brief
 *
 */
class Database : public AXSingleton<Database> {
    friend class AXSingleton<Database>;

public:
    Database() = default;

    bool Init(const std::string& path);
    bool DeInit();

    std::vector<CHANNEL_ITEM_T> GetChannelList();

protected:

private:
    sqlite3* db_ = nullptr;

};

#endif // _AX650N_AIBOX_COMPONENT_DATABASE_DATABASE_H_
