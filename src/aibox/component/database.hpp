#ifndef _AX650N_AIBOX_COMPONENT_DATABASE_H_
#define _AX650N_AIBOX_COMPONENT_DATABASE_H_

#include "AXSingleton.h"

#include "sqlite3.h"

#include <vector>
#include <string>

typedef struct {
    std::string channel_id;
    std::string channel_name;
    std::string channel_rtsp_url;

    int32_t channel_status; // 0: stopped, 1: running, 2: error

    std::string create_time;
    std::string update_time;
} CHANNEL_ITEM_T;

/**
 * @brief
 *
 */
class Database : public CAXSingleton<Database> {
    friend class CAXSingleton<Database>;

public:
    Database() = default;

    bool Init(const std::string& path);
    bool DeInit();

    bool CheckUser(const std::string& account, const std::string& password);
    bool ModifyPassword(const std::string& account, const std::string& old_password, const std::string& new_password);
    std::vector<CHANNEL_ITEM_T> GetChannelList();

protected:

private:
    sqlite3* db_ = nullptr;

};

#endif // _AX650N_AIBOX_COMPONENT_DATABASE_DATABASE_H_
