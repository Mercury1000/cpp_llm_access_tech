#include "../include/SessionManager.h"

namespace ai_chat_sdk {

SessionManager::SessionManager(const std::string &dbName)
    : _dataManager(dbName) {
  auto sessions = _dataManager.GetAllSessions();
  for (auto &session : sessions) {
    _sessions[session->_sessionId] = session;
  }
}
// 生成会话ID 会话ID格式：session_时间戳_会话计数
std::string SessionManager::generateSessionId() {
  // 会话计数自增
  _sessionCounter.fetch_add(1);
  std::time_t time = std::time(nullptr);

  // 生成会话ID
  std::ostringstream os;
  os << "session_" << time << "_" << std::setw(8) << std::setfill('0')
     << _sessionCounter;

  return os.str();
}
// 生成消息ID 消息ID格式：message_时间戳_消息计数
std::string SessionManager::generateMessageId(size_t messagecount) {
  std::time_t time = std::time(nullptr);
  std::ostringstream os;
  os << "message_" << time << "_" << std::setw(8) << std::setfill('0')
     << messagecount;
  return os.str();
}

// 提供模型名称创建会话,返回会话ID
std::string SessionManager::createSession(const std::string &modelname) {

  std::string sessionId = generateSessionId();
  std::shared_ptr<Session> session = std::make_shared<Session>(modelname);
  session->_sessionId = sessionId;

  {
    std::lock_guard<std::mutex> lock(_mutex);
    _sessions[sessionId] = session;
  }
  // 插入会话到数据库
  _dataManager.InsertSession(*session);
  return sessionId;
}

// 根据会话ID获取会话
std::shared_ptr<Session>
SessionManager::getSession(const std::string &sessionid) {
  {

    {
      std::lock_guard<std::mutex> lock(_mutex);
      // 先在内存中查找
      auto it = _sessions.find(sessionid);
      if (it != _sessions.end()) {

        it->second->_messages = _dataManager.GetSessionMessages(sessionid);
        return it->second;
      }
    }
    // 再从数据库中获取
    auto session = _dataManager.GetSession(sessionid);
    if (session == nullptr) {
      WRN("会话不存在:{}", sessionid);
      return nullptr;
    }
    {
      std::lock_guard<std::mutex> lock(_mutex);
      _sessions[session->_sessionId] = session;
    }
    session->_messages = _dataManager.GetSessionMessages(sessionid);
    return session;
  }
}
// 往指定会话中添加消息
bool SessionManager::addMessage(const std::string &sessionid,
                                const Message &message) {

  // 先获取会话
  std::shared_ptr<Session> session = getSession(sessionid);
  if (session == nullptr) {
    return false;
  }
  // 创建消息
  Message msg(message._role, message._content);
  {
    std::lock_guard<std::mutex> lock(_mutex);
    msg._messageId = generateMessageId(session->_messages.size());
    msg._timestamp = std::time(nullptr);
    // 添加消息到会话
    session->_messages.push_back(msg);
    session->_updatedAt = std::time(nullptr);
  }
  // 插入消息到数据库；成功后才打印成功日志，避免日志先于真实结果误导排查
  if (!_dataManager.InsertMessage(sessionid, msg)) {
    ERR("addMessage - 插入消息到数据库失败：sessionId :{}, messageId :{}",
        sessionid, msg._messageId);
    // 回滚内存中的消息，保持内存与数据库一致
    {
      std::lock_guard<std::mutex> lock(_mutex);
      if (!session->_messages.empty()) {
        session->_messages.pop_back();
      }
    }
    return false;
  }
  INF("addMessage - 添加消息成功,sessionId :{},message_content :{}",
      session->_sessionId, msg._content);
  return true;
}

// 获取指定会话中的所有历史消息
std::vector<Message>
SessionManager::getHistoryMessages(const std::string &sessionid) {
  // 先获取会话
  std::shared_ptr<Session> session = getSession(sessionid);
  if (session == nullptr) {
    return {};
  }
  std::lock_guard<std::mutex> lock(_mutex);
  return session->_messages;
}
// 更新会话时间戳
void SessionManager::updateSessionTimestamp(const std::string &sessionid) {

  // 先获取会话
  std::shared_ptr<Session> session = getSession(sessionid);
  if (session == nullptr) {
    return;
  }
  {
    std::lock_guard<std::mutex> lock(_mutex);
    session->_updatedAt = std::time(nullptr);
  }
  // 更新数据库
  _dataManager.UpdateSessionTimeStamp(sessionid, session->_updatedAt);
}
// 获取会话列表：返回所有会话的ID
std::vector<std::string> SessionManager::getSessionList() const {
  auto sessions = _dataManager.GetAllSessions();
  std::lock_guard<std::mutex> lock(_mutex);
  // 构建一个临时会话列表，将会话按更新时间降序排列
  std::vector<std::pair<std::time_t, std::shared_ptr<Session>>> temp;

  // 先将内存中的会话添加到临时列表
  for (auto &pair : _sessions)
    temp.emplace_back(pair.second->_updatedAt, pair.second);
  // 再判断是否需要将数据库中的会话添加到临时列表
  for (auto &session : sessions) {
    if (_sessions.find(session->_sessionId) == _sessions.end())
      temp.emplace_back(session->_updatedAt, session);
  }
  std::sort(temp.begin(), temp.end(),
            [](auto &a, auto &b) { return a.first > b.first; });

  std::vector<std::string> SessionIDList;
  SessionIDList.reserve(temp.size());
  for (auto &session : temp) {
    SessionIDList.push_back(session.second->_sessionId);
  }
  return SessionIDList;
}
// 删除指定会话
bool SessionManager::deleteSession(const std::string &sessionid) {
  {
    std::lock_guard<std::mutex> lock(_mutex);
    int ret = _sessions.erase(sessionid);
    if (ret == 0) {
      WRN("会话不存在:{}", sessionid);
      return false;
    }
  }
  _sessionCounter.fetch_sub(1);
  // 从数据库中删除会话
  bool ret = _dataManager.DeleteSession(sessionid);
  if (ret == false) {
    WRN("删除会话失败:{}", sessionid);
    return false;
  }
  return true;
}
// 清空所有会话
void SessionManager::clearSessions() {
  {
    std::lock_guard<std::mutex> lock(_mutex);
    _sessions.clear();
    _sessionCounter.store(0);
  }
  // 清空数据库中的所有会话
  if (_dataManager.DeleteAllSessions() == false) {
    ERR("删除所有会话失败");
  }
}
// 获取会话总数
uint64_t SessionManager::getSessionCount() { return _sessionCounter.load(); }

} // namespace ai_chat_sdk
