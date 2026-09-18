#include "../include/DataManager.h"

namespace ai_chat_sdk {

DataManager::DataManager(const std::string &dbName) : _db(nullptr) {
  int ret = sqlite3_open(dbName.c_str(), &_db);
  if (ret != SQLITE_OK) {
    ERR("打开数据库失败 : {}", sqlite3_errmsg(_db));
    return;
  }
  INF("打开数据库成功 : {}", dbName);
  // 设置忙等待超时，避免多线程/多进程写库时直接返回 SQLITE_BUSY
  sqlite3_busy_timeout(_db, 3000);
  if (!InitDataBase()) {
    ERR("初始化数据库失败");
    sqlite3_close(_db);
  }
}
DataManager::~DataManager() {
  if (_db) {
    sqlite3_close(_db);
  }
}
// 初始化数据库 --- 创建数据库表
bool DataManager::InitDataBase() {

  // 创建会话表
  std::string createSessionTable = R"(
        CREATE TABLE IF NOT EXISTS sessions (
            session_id TEXT NOT NULL PRIMARY KEY,
            model_name TEXT NOT NULL,
            create_time INTEGER  NOT NULL,
            update_time INTEGER NOT NULL
        );
    )";
  if (!sqlExecute(createSessionTable)) {
    return false;
  }

  // 创建消息表
  std::string createMessageTable = R"(
    CREATE TABLE IF NOT EXISTS messages (
        message_id TEXT PRIMARY KEY,
        session_id TEXT NOT NULL,
        role TEXT NOT NULL,
        content TEXT NOT NULL,
        timestamp INTEGER NOT NULL,
        FOREIGN KEY (session_id) REFERENCES sessions(session_id) ON DELETE CASCADE
    );
)";
  if (!sqlExecute(createMessageTable)) {
    return false;
  }
  return true;
}
// 执行SQL语句
bool DataManager::sqlExecute(const std::string &sql) {

  if (!_db) {
    ERR("未连接数据库");
    return false;
  }
  char *errMsg = nullptr;
  int rc = sqlite3_exec(_db, sql.c_str(), nullptr, nullptr, &errMsg);
  if (rc != SQLITE_OK) {
    ERR("执行SQL语句失败: {}", errMsg ? errMsg : sqlite3_errmsg(_db));
    sqlite3_free(errMsg);
    return false;
  }
  return true;
}
// Session相关操作
// 插入新会话
bool DataManager::InsertSession(const Session &session) {
  std::lock_guard<std::mutex> lock(_mutex);

  std::string insertSessionSql = R"(
    INSERT INTO sessions (session_id, model_name, create_time, update_time)
    VALUES (?, ?, ?, ?)
)";

  // 准备sql语句
  sqlite3_stmt *stmt = nullptr;
  int ret =
      sqlite3_prepare_v2(_db, insertSessionSql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("insertSession - 准备语句失败：{}", sqlite3_errmsg(_db));
    return false;
  }
  // 绑定参数
  sqlite3_bind_text(stmt, 1, session._sessionId.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 2, session._modelName.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_int64(stmt, 3, static_cast<int64_t>(session._createdAt));
  sqlite3_bind_int64(stmt, 4, static_cast<int64_t>(session._updatedAt));
  // 执行插入操作
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_DONE) {
    ERR("insertSession - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return false;
  }
  // 释放SQL语句
  sqlite3_finalize(stmt);
  INF("insertSession - 插入会话成功：{}", session._sessionId);
  return true;
}

// 获取指定会话信息
std::shared_ptr<Session>
DataManager::GetSession(const std::string &sessionId) const {
  std::lock_guard<std::mutex> lock(_mutex);
  std::string selectSessionSql = R"(
    SELECT model_name, create_time, update_time
    FROM sessions
    WHERE session_id = ?
)";

  // 准备SQL语句
  sqlite3_stmt *stmt = nullptr;
  auto ret =
      sqlite3_prepare_v2(_db, selectSessionSql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("getSession - 准备语句失败：{}", sqlite3_errmsg(_db));
    return nullptr;
  }
  // 绑定参数
  sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);

  // 执行查询操作
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_ROW) {
    ERR("getSession - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return nullptr;
  }

  // 从结果集中获取会话信息
  std::shared_ptr<Session> session = std::make_shared<Session>();
  session->_sessionId = sessionId;
  session->_modelName =
      reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
  session->_createdAt = sqlite3_column_int64(stmt, 1);
  session->_updatedAt = sqlite3_column_int64(stmt, 2);

  // 获取该会话的所有消息
  session->_messages = GetSessionMessagesNoLock(sessionId);

  // 释放SQL语句
  sqlite3_finalize(stmt);
  INF("getSession - 获取会话成功：{}", sessionId);
  return session;
}
// 更新指定会话时间戳
bool DataManager::UpdateSessionTimeStamp(const std::string &sessionId,
                                         int timestamp) {
  std::lock_guard<std::mutex> lock(_mutex);
  return UpdateSessionTimeStampNoLock(sessionId, timestamp);
}
bool DataManager::UpdateSessionTimeStampNoLock(const std::string &sessionId,
                                               int timestamp) {
  std::string updateSessionSql = R"(
                                                    UPDATE sessions
                                                    SET update_time = ?
                                                    WHERE session_id = ?
                                                )";

  // 准备sql语句
  sqlite3_stmt *stmt = nullptr;
  int ret =
      sqlite3_prepare_v2(_db, updateSessionSql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("updateSessionTimeStamp - 准备语句失败：{}", sqlite3_errmsg(_db));
    return false;
  }
  // 绑定参数
  sqlite3_bind_int64(stmt, 1, static_cast<int64_t>(timestamp));
  sqlite3_bind_text(stmt, 2, sessionId.c_str(), -1, SQLITE_TRANSIENT);
  // 执行更新操作
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_DONE) {
    ERR("updateSessionTimeStamp - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return false;
  }
  // 释放SQL语句
  sqlite3_finalize(stmt);
  return true;
}
// 删除指定会话 --- 注意：删除会话也需要删除会话中的所有消息记录
bool DataManager::DeleteSession(const std::string &sessionId) {
  std::lock_guard<std::mutex> lock(_mutex);

  std::string deleteSessionSql = R"(
      DELETE FROM sessions
      WHERE session_id = ?
    )";

  // 准备sql语句
  sqlite3_stmt *stmt = nullptr;
  int ret =
      sqlite3_prepare_v2(_db, deleteSessionSql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("deleteSession - 准备语句失败：{}", sqlite3_errmsg(_db));
    return false;
  }
  // 绑定参数
  sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);
  // 执行删除操作
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_DONE) {
    ERR("deleteSession - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return false;
  }
  // 释放SQL语句
  sqlite3_finalize(stmt);
  INF("deleteSession - 删除会话成功：{}", sessionId);
  return true;
}

bool DataManager::DeleteAllSessions() {
  std::lock_guard<std::mutex> lock(_mutex);
  std::string deleteAllSessionsSql = R"(
      DELETE FROM sessions
    )";

  // 准备sql语句
  sqlite3_stmt *stmt = nullptr;
  int ret =
      sqlite3_prepare_v2(_db, deleteAllSessionsSql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("deleteAllSessions - 准备语句失败：{}", sqlite3_errmsg(_db));
    return false;
  }
  // 执行删除操作
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_DONE) {
    ERR("deleteAllSessions - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return false;
  }
  // 释放SQL语句
  sqlite3_finalize(stmt);
  INF("deleteAllSessions - 删除所有会话成功");
  return true;
}

// 获取所有会话ID
std::vector<std::string> DataManager::GetAllSessionIds() const {
  std::lock_guard<std::mutex> lock(_mutex);
  // 按照时间戳降序查询所有会话ID
  std::string selectSessionIdsSql = R"(
      SELECT session_id FROM sessions
      ORDER BY update_time DESC
    )";

  // 准备SQL语句
  sqlite3_stmt *stmt = nullptr;
  int ret =
      sqlite3_prepare_v2(_db, selectSessionIdsSql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("GetAllSessionIds - 准备语句失败：{}", sqlite3_errmsg(_db));
    return {};
  }
  // 执行查询操作
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_ROW && ret != SQLITE_DONE) {
    ERR("GetAllSessionIds - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return {};
  }

  // 从结果集中获取所有会话ID
  std::vector<std::string> sessionIds;
  // 第一次 sqlite3_step 的结果已在上面的 ret 中取得，先收集首行，
  if (ret == SQLITE_ROW) {
    sessionIds.push_back(
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0)));
  }

  while (sqlite3_step(stmt) == SQLITE_ROW) {
    sessionIds.push_back(
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0)));
  }
  // 释放SQL语句
  INF("GetAllSessionIds - 获取所有会话ID成功，会话总数：{}", sessionIds.size());
  sqlite3_finalize(stmt);
  return sessionIds;
}
// 获取所有会话信息
std::vector<std::shared_ptr<Session>> DataManager::GetAllSessions() const {
  std::lock_guard<std::mutex> lock(_mutex);
  // 构建SQL语句
  std::string selectSQL = R"(
      SELECT session_id, model_name, create_time, update_time FROM sessions ORDER BY update_time DESC;
  )";

  // 准备SQL语句
  sqlite3_stmt *stmt = nullptr;
  auto ret = sqlite3_prepare_v2(_db, selectSQL.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("GetAllSessions - 准备语句失败：{}", sqlite3_errmsg(_db));
    return {};
  }

  // 从结果集中获取所有会话信息
  std::vector<std::shared_ptr<Session>> sessions;
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    auto session = std::make_shared<Session>();
    session->_sessionId =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
    session->_modelName =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
    session->_createdAt = sqlite3_column_int64(stmt, 2);
    session->_updatedAt = sqlite3_column_int64(stmt, 3);
    sessions.push_back(session);

    // 历史信息暂时不获取，需要时再获取
  }
  // 释放SQL语句
  INF("GetAllSessions - 获取所有会话信息成功，会话总数：{}", sessions.size());
  sqlite3_finalize(stmt);
  return sessions;
}

// 获取会话总数
size_t DataManager::GetSessionCount() const {
  std::lock_guard<std::mutex> lock(_mutex);
  std::string selectSessionCountSql = R"(
      SELECT COUNT(*) FROM sessions
    )";

  // 准备SQL语句
  sqlite3_stmt *stmt = nullptr;
  int ret = sqlite3_prepare_v2(_db, selectSessionCountSql.c_str(), -1, &stmt,
                               nullptr);
  if (ret != SQLITE_OK) {
    ERR("GetSessionCount - 准备语句失败：{}", sqlite3_errmsg(_db));
    return 0;
  }
  // 执行查询操作
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_ROW && ret != SQLITE_DONE) {
    ERR("GetSessionCount - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return 0;
  }
  // 从结果集中获取会话总数
  size_t sessionCount = sqlite3_column_int64(stmt, 0);
  // 释放SQL语句
  sqlite3_finalize(stmt);
  INF("GetSessionCount - 获取会话总数成功：{}", sessionCount);
  return sessionCount;
}

// Message相关操作
// 插入新消息 --- 注意要更新会话时间戳
bool DataManager::InsertMessage(const std::string &sessionId,
                                const Message &message) {
  std::lock_guard<std::mutex> lock(_mutex);

  std::string insertMessageSql = R"(
    INSERT INTO messages (message_id, session_id, role, content, timestamp)
    VALUES (?, ?, ?, ?, ?)
  )";

  // 准备SQL语句
  sqlite3_stmt *stmt = nullptr;
  int ret =
      sqlite3_prepare_v2(_db, insertMessageSql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("InsertMessage - 准备语句失败：{}", sqlite3_errmsg(_db));
    return false;
  }
  // 绑定参数
  sqlite3_bind_text(stmt, 1, message._messageId.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 2, sessionId.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 3, message._role.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, message._content.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_int64(stmt, 5, static_cast<int64_t>(message._timestamp));
  // 执行插入操作
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_DONE) {
    ERR("InsertMessage - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return false;
  }

  // 更新会话时间戳
  ret = UpdateSessionTimeStampNoLock(sessionId, message._timestamp);
  if (!ret) {
    ERR("InsertMessage - 更新会话时间戳失败");
    sqlite3_finalize(stmt);
    return false;
  }

  // 释放SQL语句
  sqlite3_finalize(stmt);
  INF("InsertMessage - 插入新消息成功");
  return true;
}
// 获取指定会话中的所有消息记录
std::vector<Message>
DataManager::GetSessionMessagesNoLock(const std::string &sessionId) const {
  std::string selectMessageSql = R"(
    SELECT message_id, role, content, timestamp
    FROM messages
    WHERE session_id = ?
  )";
  // 准备SQL语句
  sqlite3_stmt *stmt = nullptr;
  int ret =
      sqlite3_prepare_v2(_db, selectMessageSql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("GetSessionMessages - 准备语句失败：{}", sqlite3_errmsg(_db));
    return {};
  }
  // 绑定参数
  sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);
  // 执行查询操作
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_ROW && ret != SQLITE_DONE) {
    ERR("GetSessionMessages - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return {};
  }
  // 从结果集中获取所有消息记录
  std::vector<Message> messages;
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    Message message;
    message._messageId =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
    message._role =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
    message._content =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
    message._timestamp = sqlite3_column_int64(stmt, 3);
    messages.push_back(message);
  }
  // 释放SQL语句
  sqlite3_finalize(stmt);
  INF("GetSessionMessages - 获取会话历史消息成功，消息总数：{}",
      messages.size());
  return messages;
}

std::vector<Message>
DataManager::GetSessionMessages(const std::string &sessionId) const {
  std::lock_guard<std::mutex> lock(_mutex);
  return GetSessionMessagesNoLock(sessionId);
}

// 删除指定会话中的所有消息记录
bool DataManager::DeleteSessionMessages(const std::string &sessionId) {
  std::lock_guard<std::mutex> lock(_mutex);
  std::string deleteMessageSql = R"(
        DELETE FROM messages
        WHERE session_id = ?
      )";
  // 准备SQL语句
  sqlite3_stmt *stmt = nullptr;
  int ret =
      sqlite3_prepare_v2(_db, deleteMessageSql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("DeleteSessionMessages - 准备语句失败：{}", sqlite3_errmsg(_db));
    return false;
  }
  // 绑定参数
  sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);
  // 执行删除操作
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_DONE) {
    ERR("DeleteSessionMessages - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return false;
  }
  // 释放SQL语句
  sqlite3_finalize(stmt);
  INF("DeleteSessionMessages - 删除会话历史消息成功");
  return true;
}

} // namespace ai_chat_sdk
