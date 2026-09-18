#pragma once
#include "common.h"
#include "util/log.h"
#include <memory>
#include <mutex>
#include <sqlite3.h>

namespace ai_chat_sdk {

class DataManager {
public:
  DataManager(const std::string &dbName);
  ~DataManager();

  // Session相关操作
  // 插入新会话
  bool InsertSession(const Session &info);
  // 获取指定会话信息
  std::shared_ptr<Session> GetSession(const std::string &sessionId) const;
  // 更新指定会话时间戳
  bool UpdateSessionTimeStamp(const std::string &sessionId, int timestamp);
  // 删除指定会话 --- 注意：删除会话也需要删除会话中的所有消息记录
  bool DeleteSession(const std::string &sessionId);
  // 删除所有会话
  bool DeleteAllSessions();
  // 获取所有会话ID
  std::vector<std::string> GetAllSessionIds() const;
  // 获取所有会话信息
  std::vector<std::shared_ptr<Session>> GetAllSessions() const;
  // 获取会话总数
  size_t GetSessionCount() const;

  // Message相关操作
  // 插入新消息 --- 注意要更新会话时间戳
  bool InsertMessage(const std::string &sessionId, const Message &info);
  // 获取指定会话中的所有消息记录
  std::vector<Message> GetSessionMessages(const std::string &sessionId) const;
  // 删除指定会话中的所有消息记录
  bool DeleteSessionMessages(const std::string &sessionId);

private:
  // 初始化数据库 --- 创建数据库表
  bool InitDataBase();
  // 执行SQL语句
  bool sqlExecute(const std::string &sql);

  // 更新指定会话时间戳 --- 不加锁
  bool UpdateSessionTimeStampNoLock(const std::string &sessionId,
                                    int timestamp);
  // 获取指定会话中的所有消息记录 --- 不加锁
  std::vector<Message>
  GetSessionMessagesNoLock(const std::string &sessionId) const;

private:
  sqlite3 *_db = nullptr;
  std::string _dbName;
  mutable std::mutex _mutex;
};
} // namespace ai_chat_sdk
