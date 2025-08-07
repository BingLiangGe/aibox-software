#ifndef _AX650N_AIBOX_COMPONENT_DATABASE_H_
#define _AX650N_AIBOX_COMPONENT_DATABASE_H_

#include "AXSingleton.h"

#include "sqlite3.h"

#include <vector>
#include <string>

typedef struct {
    std::string device_id;
    std::string device_name;
    std::string device_describe;
    std::string rtsp_url;
    int32_t device_status; // 0: online, 1: offline
    std::string create_time;
    std::string update_time;
} DEVICE_ITEM_T;

typedef struct {
    std::string task_id;
    std::string task_name;
    std::string task_describe;
    std::string device_id;
    std::string rtsp_url;
    std::string push_url;
    int32_t task_status; // 0: stopped, 1: running, 2: error
    std::string create_time;
    std::string update_time;
} DEVICE_TASK_ITEM_T;

typedef struct {
    std::string device_id;
    std::string device_name;
    std::string message_type;
    std::string message_content;
    std::string image_path;
    std::string create_time;
} DEVICE_MESSAGE_ITEM_T;

typedef struct {
    std::string folder_id;
    std::string folder_name;
    int32_t face_count;
    std::string create_time;
    std::string update_time;
} FACE_FOLDER_ITEM_T;

typedef struct {
    std::string face_id;
    std::string folder_id;
    std::string name;
    int32_t gender;
    int32_t age;
    std::string phone;
    std::string image_path;
    int32_t blacklist; // 0: not in blacklist, 1: in blacklist
    std::vector<float> feature; // face feature data
    std::string create_time;
    std::string update_time;
} FACE_ITEM_T;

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
    
    std::vector<DEVICE_ITEM_T> GetDeviceList(int32_t page, int32_t size, int32_t status, const std::string& name, int32_t& total);
    DEVICE_ITEM_T GetDeviceById(const std::string& id);
    bool AddDevice(const DEVICE_ITEM_T& item);
    bool UpdateDevice(const DEVICE_ITEM_T& item);
    bool RemoveDevice(const std::string& id);

    std::vector<DEVICE_TASK_ITEM_T> GetDeviceTaskList(int32_t page, int32_t size, int32_t status, const std::string& name, int32_t& total);
    DEVICE_TASK_ITEM_T GetDeviceTaskById(const std::string& id);
    bool AddDeviceTask(const DEVICE_TASK_ITEM_T& item);
    bool UpdateDeviceTask(const DEVICE_TASK_ITEM_T& item);
    bool RemoveDeviceTask(const std::string& id);

    std::vector<DEVICE_MESSAGE_ITEM_T> GetDeviceMessageList(int32_t page, int32_t size, int32_t& total);
    bool AddDeviceMessage(const DEVICE_MESSAGE_ITEM_T& item);
    bool RemoveDeviceMessage(const std::vector<std::string> ids);

    std::vector<FACE_FOLDER_ITEM_T> GetFaceFolderList();
    FACE_FOLDER_ITEM_T GetFaceFolderById(const std::string& folder_id);
    bool AddFaceFolder(const FACE_FOLDER_ITEM_T& item);
    bool UpdateFaceFolder(const FACE_FOLDER_ITEM_T& item);
    bool RemoveFaceFolder(const std::string& id);

    std::vector<FACE_ITEM_T> GetFaceListByFolderId(const std::string& id);
    FACE_ITEM_T GetFaceById(const std::string& id);
    bool AddFace(const FACE_ITEM_T& item);
    bool UpdateFace(const FACE_ITEM_T& item);
    bool RemoveFace(const std::string& id);

protected:
    const char* SafeGetText(sqlite3_stmt* stmt, int col);

private:
    sqlite3* db_ = nullptr;

};

#endif // _AX650N_AIBOX_COMPONENT_DATABASE_DATABASE_H_
