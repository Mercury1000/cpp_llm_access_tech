#pragma once
#include "DataManager.h"
#include <atomic>
#include <iomanip>
#include <sstream>
#include <unordered_map>

namespace ai_chat_sdk {

class SessionManager {
public:
  SessionManager(const std::string &dbName = "AIChatDB.db");
  // 提供模型名称创建会话,返回会话ID
  std::string createSession(const std::string &modelname);
  // 根据会话ID获取会话
  std::shared_ptr<Session> getSession(const std::string &sessionid);
  // 往指定会话中添加消息
  bool addMessage(const std::string &sessionid, const Message &message);
  // 获取指定会话中的所有消息
  std::vector<Message> getHistoryMessages(const std::string &sessionid);
  // 更新会话时间戳
  void updateSessionTimestamp(const std::string &sessionid);
  // 获取会话列表
  std::vector<std::string> getSessionList() const;
  // 删除指定会话
  bool deleteSession(const std::string &sessionid);
  // 清空所有会话
  void clearSessions();
  // 获取会话总数
  uint64_t getSessionCount();

private:
  std::string generateSessionId();
  std::string generateMessageId(size_t messagecount);

private:
  mutable std::mutex _mutex;
  // 管理所有会话信息
  std::unordered_map<std::string, std::shared_ptr<Session>>
      _sessions;                               // 会话ID : 会话对象
  std::atomic<uint64_t> _sessionCounter = {0}; // 会话总数
  DataManager _dataManager;
};

} // namespace ai_chat_sdk
