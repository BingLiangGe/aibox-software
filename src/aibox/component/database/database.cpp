#include "database.hpp"

#include "md5.h"

#include "app_log_api.h"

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
        sqlite3_bind_text(stmt, 2, MD5("admin").hexdigest().c_str(), -1, SQLITE_STATIC);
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

    // 创建channels表
    const char* create_channels_table = 
        "CREATE TABLE IF NOT EXISTS channels (id INTEGER PRIMARY KEY AUTOINCREMENT, channel_id TEXT, channel_name TEXT, channel_rtsp_url TEXT, create_time TEXT, update_time TEXT);";
    ret = sqlite3_exec(db_, create_channels_table, nullptr, nullptr, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "create channels table failed: %s", sqlite3_errmsg(db_));
        return false;
    }

    // 创建channel_message表
    const char* create_channel_message_table = 
        "CREATE TABLE IF NOT EXISTS channel_message (id INTEGER PRIMARY KEY AUTOINCREMENT, channel_id TEXT, channel_name TEXT, message_type TEXT, message_content TEXT, image_path TEXT, create_time TEXT);";
    ret = sqlite3_exec(db_, create_channel_message_table, nullptr, nullptr, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "create channel message table failed: %s", sqlite3_errmsg(db_));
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

std::vector<CHANNEL_ITEM_T> Database::GetChannelList() {
    std::vector<CHANNEL_ITEM_T> channels;

    const char* sql = "SELECT channel_id, channel_name, channel_rtsp_url, create_time, update_time FROM channels;";
    sqlite3_stmt* stmt;
    int ret = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
        LOG_MM_E(TAG, "sqlite prepare failed: %s", sqlite3_errmsg(db_));
        return channels;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        CHANNEL_ITEM_T item;
        item.channel_id = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        item.channel_name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        item.channel_rtsp_url = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        item.create_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        item.update_time = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
        channels.push_back(item);
    }

    sqlite3_finalize(stmt);
    return channels;
}
