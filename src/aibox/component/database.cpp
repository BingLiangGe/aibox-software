#include "database.hpp"

#include "md5.hpp"

#include "AppLogApi.h"

#define TAG "DATABASE"

bool Database::Init(const std::string& path) {
    // 打开数据库
    int ret = sqlite3_open(path.c_str(), &db_);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "open database failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    // 创建users表
    const char *create_users_table = 
        "CREATE TABLE IF NOT EXISTS users (id INTEGER PRIMARY KEY AUTOINCREMENT, account TEXT UNIQUE, password TEXT, tenant_id TEXT, access_key TEXT, secret_key TEXT);";
    ret = sqlite3_exec(db_, create_users_table, nullptr, nullptr, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "create users table failed: %s", sqlite3_errmsg(db_));
        sqlite3_close(db_);
        return false;
    }

    // 检查管理员账户是否存在
    sqlite3_stmt* stmt;
    ret = sqlite3_prepare_v2(db_, "SELECT 1 FROM users WHERE account = 'admin' LIMIT 1;", -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlte prepare failed: %s", sqlite3_errmsg(db_));
        sqlite3_close(db_);
        return false;
    }

    bool admin_exists = false;
    if (sqlite3_step(stmt) == SQLITE_ROW) admin_exists = true;
    sqlite3_finalize(stmt);

    // 如果不存在则插入管理员
    if (!admin_exists) {
        ret = sqlite3_prepare_v2(db_, "INSERT INTO users (account, password, tenant_id, access_key, secret_key) VALUES (?, ?, ?, ?, ?);", -1, &stmt, nullptr);
        if (ret != SQLITE_OK) {
            LOG_MM_E(TAG, "sqlite prepare insert users failed: %s", sqlite3_errmsg(db_));
            sqlite3_close(db_);
            return false;
        }

        // 绑定参数
        sqlite3_bind_text(stmt, 1, "admin", -1, SQLITE_STATIC);
        auto password = MD5("admin").hexdigest();
        sqlite3_bind_text(stmt, 2, password.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 3, "", -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 4, "", -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 5, "", -1, SQLITE_STATIC);

        ret = sqlite3_step(stmt);
        if (ret != SQLITE_DONE) {
            LOG_MM_E(TAG, "insert users failed: %s", sqlite3_errmsg(db_));
            sqlite3_finalize(stmt);
            sqlite3_close(db_);
            return false;
        }

        sqlite3_finalize(stmt);
    }

    // 创建devices表
    const char* create_devices_table = 
        "CREATE TABLE IF NOT EXISTS devices (id INTEGER PRIMARY KEY AUTOINCREMENT, device_id TEXT, device_name TEXT, device_status INTEGER, rtsp_url TEXT, create_time TEXT, update_time TEXT);";
    ret = sqlite3_exec(db_, create_devices_table, nullptr, nullptr, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "create devices table failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    // 创建device_message表
    const char* create_device_message_table = 
        "CREATE TABLE IF NOT EXISTS device_message (id INTEGER PRIMARY KEY AUTOINCREMENT, device_id TEXT, device_name TEXT, message_type TEXT, message_content TEXT, image_path TEXT, create_time TEXT);";
    ret = sqlite3_exec(db_, create_device_message_table, nullptr, nullptr, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "create device message table failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    // 创建face_folders表
    const char* create_face_folders_table = 
        "CREATE TABLE IF NOT EXISTS face_folders (id INTEGER PRIMARY KEY AUTOINCREMENT, folder_id TEXT, folder_name TEXT, face_count INTEGER, create_time TEXT, update_time TEXT);";
    ret = sqlite3_exec(db_, create_face_folders_table, nullptr, nullptr, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "create face folders failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    // 创建faces表
    const char* create_faces_table = 
        "CREATE TABLE IF NOT EXISTS faces (id INTEGER PRIMARY KEY AUTOINCREMENT, folder_id INTEGER, face_id TEXT, name TEXT, gender INTEGER, age INTEGER, phone TEXT, image_path TEXT, blacklist INTEGER, feature BLOB, create_time TEXT, update_time TEXT);";
    ret = sqlite3_exec(db_, create_faces_table, nullptr, nullptr, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "create faces table failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    LOG_MM_I(TAG, "init database successfully");

    return true;
}

bool Database::DeInit() {
    // 关闭数据库
    if (sqlite3_close(db_) != SQLITE_OK) {
        LOG_MM_E(TAG, "close database failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    db_ = nullptr;
    LOG_MM_I(TAG, "close database successfully");

    return true;
}

bool Database::CheckUser(const std::string& account, const std::string& password) {
    int rc = SQLITE_OK;
    sqlite3_stmt *stmt = nullptr;
    if ((rc = sqlite3_prepare_v2(db_, "SELECT password FROM users WHERE account=?", -1, &stmt, nullptr)) != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare select users failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, account.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        sqlite3_finalize(stmt);
        LOG_MM_E(TAG, "The account or password is incorrect.");
        return false;
    }

    // get the stored password
    const char *store_password = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
    std::string md5_password(store_password);
    if (password == md5_password) {
        return true;
    } else {
        LOG_MM_E(TAG, "The account or password is incorrect.");
    }
    sqlite3_finalize(stmt);

    return false;
}

bool Database::ModifyPassword(const std::string& account, const std::string& old_password, const std::string& new_password) {
    int rc = SQLITE_OK;

    sqlite3_stmt *stmt = nullptr;
    rc = sqlite3_exec(db_, "BEGIN TRANSACTION", 0, 0, 0);
    if (rc != SQLITE_OK) {
        return false;
    }

    // step 1 verify your old password
    if (SQLITE_OK != sqlite3_prepare_v2(db_, "SELECT password FROM users WHERE account = ?", -1, &stmt, nullptr)) {
        sqlite3_exec(db_, "ROLLBACK", 0, 0, 0);
        LOG_MM_E(TAG, "sqlite prepare select users failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, account.c_str(), -1, SQLITE_TRANSIENT);
    if (SQLITE_ROW != sqlite3_step(stmt)) {
        sqlite3_finalize(stmt);
        sqlite3_exec(db_, "ROLLBACK", 0, 0, 0);
        LOG_MM_E(TAG, "The account or password is incorrect.");
        return false;
    }

    // get the stored password
    const char *stored_password = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));

    // password verification
    std::string md5_password(stored_password);
    if (old_password != md5_password) {
        sqlite3_finalize(stmt);
        sqlite3_exec(db_, "ROLLBACK", 0, 0, 0);
        LOG_MM_E(TAG, "The account or password is incorrect.");
        return false;
    }

    sqlite3_finalize(stmt);

    // step 2 update your password
    if (SQLITE_OK != sqlite3_prepare_v2(db_, "UPDATE users SET password = ? WHERE account = ?", -1, &stmt, nullptr)) {
        sqlite3_exec(db_, "ROLLBACK", 0, 0, 0);
        LOG_MM_E(TAG, "sqlite prepare update users failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, new_password.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, account.c_str(), -1, SQLITE_TRANSIENT);

    if (SQLITE_DONE != sqlite3_step(stmt)) {
        sqlite3_exec(db_, "ROLLBACK", 0, 0, 0);
        LOG_MM_E(TAG, "sqlite prepare update users failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_finalize(stmt);

    if (SQLITE_OK != sqlite3_exec(db_, "COMMIT", 0, 0, 0)) {
        sqlite3_exec(db_, "ROLLBACK", 0, 0, 0);
        return false;
    }

    int affected_rows = sqlite3_changes(db_);
    return affected_rows > 0;
}

std::vector<DEVICE_ITEM_T> Database::GetDeviceList() {
    std::vector<DEVICE_ITEM_T> channels;

    const char* sql = "SELECT device_id, device_name, device_status, rtsp_url, create_time, update_time FROM channels;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return channels;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        DEVICE_ITEM_T item;
        item.device_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        item.device_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        item.device_status = sqlite3_column_int(stmt, 2);
        item.rtsp_url = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        item.create_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        item.update_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
        channels.push_back(item);
    }

    sqlite3_finalize(stmt);
    return channels;
}

DEVICE_ITEM_T Database::GetDeviceById(std::string device_id) {
    DEVICE_ITEM_T item;

    const char* sql = "SELECT device_id, device_name, device_status, rtsp_url, create_time, update_time FROM devices WHERE device_id = ?;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return item;
    }

    sqlite3_bind_text(stmt, 1, device_id.c_str(), -1, SQLITE_STATIC);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        item.device_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        item.device_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        item.device_status = sqlite3_column_int(stmt, 2);
        item.rtsp_url = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        item.create_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        item.update_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
    }

    sqlite3_finalize(stmt);
    return item;
}

bool Database::AddDevice(const DEVICE_ITEM_T& item) {
    const char* sql = "INSERT INTO devices (channel_id, channel_name, channel_status, rtsp_url, create_time, update_time) VALUES (?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, item.device_id.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, item.device_name.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 3, item.device_status);
    sqlite3_bind_text(stmt, 4, item.rtsp_url.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 5, item.create_time.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 6, item.update_time.c_str(), -1, SQLITE_STATIC);

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "insert device failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

bool Database::UpdateDevice(const DEVICE_ITEM_T& item) {
    const char* sql = "UPDATE devices SET device_name = ?, device_status = ?, rtsp_url = ?, update_time = ? WHERE device_id = ?;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, item.device_name.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 2, item.device_status);
    sqlite3_bind_text(stmt, 3, item.rtsp_url.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 4, item.update_time.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 5, item.device_id.c_str(), -1, SQLITE_STATIC);

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "update device failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

bool Database::RemoveDevice(const std::string& device_id) {
    const char* sql = "DELETE FROM devices WHERE device_id = ?;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, device_id.c_str(), -1, SQLITE_STATIC);

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "delete device failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

std::vector<DEVICE_MESSAGE_ITEM_T> Database::GetDeviceMessageList() {
    std::vector<DEVICE_MESSAGE_ITEM_T> messages;

    const char* sql = "SELECT device_id, device_name, message_type, message_content, image_path, create_time FROM device_message;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return messages;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        DEVICE_MESSAGE_ITEM_T item;
        item.device_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        item.device_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        item.message_type = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        item.message_content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        item.image_path = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        item.create_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
        messages.push_back(item);
    }

    sqlite3_finalize(stmt);
    return messages;
}

bool Database::AddDeviceMessage(const DEVICE_MESSAGE_ITEM_T& item) {
    const char* sql = "INSERT INTO device_message (device_id, device_name, message_type, message_content, image_path, create_time) VALUES (?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, item.device_id.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, item.device_name.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, item.message_type.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 4, item.message_content.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 5, item.image_path.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 6, item.create_time.c_str(), -1, SQLITE_STATIC);

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "insert device message failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

bool Database::RemoveDeviceMessage(const std::vector<std::string> ids) {
    if (ids.empty()) {
        LOG_MM_E(TAG, "No message IDs provided for deletion.");
        return false;
    }

    std::string sql = "DELETE FROM device_message WHERE id IN (";
    for (size_t i = 0; i < ids.size(); ++i) {
        sql += "?";
        if (i < ids.size() - 1) {
            sql += ", ";
        }
    }
    sql += ");";

    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    for (size_t i = 0; i < ids.size(); ++i) {
        sqlite3_bind_text(stmt, static_cast<int>(i + 1), ids[i].c_str(), -1, SQLITE_STATIC);
    }

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "delete device messages failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

std::vector<FACE_FOLDER_ITEM_T> Database::GetFaceFolderList() {
    std::vector<FACE_FOLDER_ITEM_T> folders;

    const char* sql = "SELECT folder_id, folder_name, face_count, create_time, update_time FROM face_folders;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return folders;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        FACE_FOLDER_ITEM_T item;
        item.folder_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        item.folder_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        item.face_count = sqlite3_column_int(stmt, 2);
        item.create_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        item.update_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        folders.push_back(item);
    }

    sqlite3_finalize(stmt);
    return folders;
}

FACE_FOLDER_ITEM_T Database::GetFaceFolderById(const std::string& folder_id) {
    FACE_FOLDER_ITEM_T item;

    const char* sql = "SELECT folder_id, folder_name, face_count, create_time, update_time FROM face_folders WHERE folder_id = ?;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return item;
    }

    sqlite3_bind_text(stmt, 1, folder_id.c_str(), -1, SQLITE_STATIC);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        item.folder_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        item.folder_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        item.face_count = sqlite3_column_int(stmt, 2);
        item.create_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        item.update_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
    }

    sqlite3_finalize(stmt);
    return item;
}

bool Database::AddFaceFolder(const FACE_FOLDER_ITEM_T& item) {
    const char* sql = "INSERT INTO face_folders (folder_id, folder_name, face_count, create_time, update_time) VALUES (?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, item.folder_id.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, item.folder_name.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 3, item.face_count);
    sqlite3_bind_text(stmt, 4, item.create_time.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 5, item.update_time.c_str(), -1, SQLITE_STATIC);

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "insert face folder failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

bool Database::UpdateFaceFolder(const FACE_FOLDER_ITEM_T& item) {
    const char* sql = "UPDATE face_folders SET folder_name = ?, face_count = ?, update_time = ? WHERE folder_id = ?;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, item.folder_name.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 2, item.face_count);
    sqlite3_bind_text(stmt, 3, item.update_time.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 4, item.folder_id.c_str(), -1, SQLITE_STATIC);

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "update face folder failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

bool Database::RemoveFaceFolder(const std::string& folder_id) {
    const char* sql = "DELETE FROM face_folders WHERE folder_id = ?;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, folder_id.c_str(), -1, SQLITE_STATIC);

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "delete face folder failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

std::vector<FACE_ITEM_T> Database::GetFaceListByFolderId(const std::string& folder_id) {
    std::vector<FACE_ITEM_T> faces;

    const char* sql = "SELECT face_id, folder_id, name, gender, age, phone, image_path, blacklist, feature, create_time, update_time FROM faces;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return faces;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        FACE_ITEM_T item;
        item.face_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        item.folder_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        item.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        item.gender = sqlite3_column_int(stmt, 3);
        item.age = sqlite3_column_int(stmt, 4);
        item.phone = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
        item.image_path = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
        item.blacklist = sqlite3_column_int(stmt, 7);
        const void* feature_blob = sqlite3_column_blob(stmt, 8);
        int feature_size = sqlite3_column_bytes(stmt, 8);
        if (feature_blob && feature_size == sizeof(float) * 512) {
            const float* feature_ptr = static_cast<const float*>(feature_blob);
            for (int i = 0; i < 512; ++i) {
                item.feature.push_back(feature_ptr[i]);
            }
        }
        item.create_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
        item.update_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 10));
        faces.push_back(item);
    }

    sqlite3_finalize(stmt);
    return faces;
}

FACE_ITEM_T Database::GetFaceById(const std::string& face_id) {
    FACE_ITEM_T item;

    const char* sql = "SELECT face_id, folder_id, name, gender, age, phone, image_path, blacklist, feature, create_time, update_time FROM faces WHERE face_id = ?;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return item;
    }

    sqlite3_bind_text(stmt, 1, face_id.c_str(), -1, SQLITE_STATIC);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        item.face_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        item.folder_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        item.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        item.gender = sqlite3_column_int(stmt, 3);
        item.age = sqlite3_column_int(stmt, 4);
        item.phone = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
        item.image_path = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
        item.blacklist = sqlite3_column_int(stmt, 7);
        const void* feature_blob = sqlite3_column_blob(stmt, 8);
        int feature_size = sqlite3_column_bytes(stmt, 8);
        if (feature_blob && feature_size == sizeof(float) * 512) {
            const float* feature_ptr = static_cast<const float*>(feature_blob);
            for (int i = 0; i < 512; ++i) {
                item.feature.push_back(feature_ptr[i]);
            }
        }
        item.create_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 9));
        item.update_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 10));
    }

    sqlite3_finalize(stmt);
    return item;
}

bool Database::AddFace(const FACE_ITEM_T& item) {
    const char* sql = "INSERT INTO faces (face_id, folder_id, name, gender, age, phone, image_path, blacklist, feature, create_time, update_time) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    float feature[512] = {0};
    sqlite3_bind_text(stmt, 1, item.face_id.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, item.folder_id.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, item.name.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 4, item.gender);
    sqlite3_bind_int(stmt, 5, item.age);
    sqlite3_bind_text(stmt, 6, item.phone.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 7, item.image_path.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 8, item.blacklist);
    sqlite3_bind_blob(stmt, 9, feature, sizeof(float) * 512, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 10, item.create_time.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 11, item.update_time.c_str(), -1, SQLITE_STATIC);

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "insert face folder failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

bool Database::UpdateFace(const FACE_ITEM_T& item) {
    const char* sql = "UPDATE faces SET face_id = ?, folder_id = ?, name = ?, gender = ?, age = ?, phone = ?, image_path = ?, blacklist = ?, feature = ?, update_time = ? WHERE face_id = ?;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    float feature[512] = {0};
    sqlite3_bind_text(stmt, 1, item.face_id.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, item.folder_id.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, item.name.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 4, item.gender);
    sqlite3_bind_int(stmt, 5, item.age);
    sqlite3_bind_text(stmt, 6, item.phone.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 7, item.image_path.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 8, item.blacklist);
    sqlite3_bind_blob(stmt, 9, feature, sizeof(float) * 512, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 10, item.create_time.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 11, item.update_time.c_str(), -1, SQLITE_STATIC);

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "update face folder failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}

bool Database::RemoveFace(const std::string& face_id) {
    const char* sql = "DELETE FROM faces WHERE face_id = ?;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, face_id.c_str(), -1, SQLITE_STATIC);

    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
        LOG_MM_E(TAG, "delete face failed: %s", sqlite3_errmsg(db_));
        sqlite3_finalize(stmt);
        return false;
    }

    sqlite3_finalize(stmt);
    return true;
}
