#pragma once
#include "common.h"
#include "util/log.h"
#include <functional>
#include <httplib.h>
#include <jsoncpp/json/json.h>
#include <map>

namespace ai_chat_sdk {
class LLMProvider {
public:
  // 初始化模型
  virtual bool
  initModel(const std::map<std::string, std::string> &modelConfig) = 0;
  // 检测模型是否有效
  virtual bool isAvailable() const = 0;
  // 获取模型名称
  virtual std::string getModelName() const = 0;
  // 获取模型描述
  virtual std::string getModelDesc() const = 0;
  // 发送消息 - 全量返回
  virtual std::string
  sendMessage(const std::vector<Message> &messages,
              const std::map<std::string, std::string> &requestParam) = 0;
  // 发送消息 - 增量返回 - 流式响应
  virtual std::string sendMessageStream(
      const std::vector<Message> &messages,
      const std::map<std::string, std::string> &requestParam,
      std::function<void(const std::string &, bool, bool)>
          callback) = 0; // callback(chunk, isReasoning, last):
                         // chunk：本次增量文本；
                         // isReasoning：true=思考链片段，false=正文片段；
                         // last：true=流结束（此时 chunk 为空）
protected:
  bool _isAvailable = false; // 标记模型是否有效
  std::string _apiKey;       // API密钥
  std::string _endpoint;     // 模型API endpoint  base url
  std::string _proxyHost;    // HTTP代理地址，为空表示不走代理
  int _proxyPort = 0;        // HTTP代理端口，0 表示不走代理
};

inline double parseDouble(const std::string &s, double def = 0.7) {
  try {
    return std::stod(s);
  } catch (...) {
    return def;
  }
}
inline int parseInt(const std::string &s, int def = 2048) {
  try {
    return std::stoi(s);
  } catch (...) {
    return def;
  }
}
// 解析 "host:port" 格式的代理配置，成功时返回 true 并填充 host/port
inline bool parseProxy(const std::string &proxy, std::string &host, int &port) {
  if (proxy.empty()) {
    return false;
  }
  auto pos = proxy.rfind(':');
  if (pos == std::string::npos || pos == 0 || pos + 1 >= proxy.size()) {
    return false;
  }
  host = proxy.substr(0, pos);
  try {
    port = std::stoi(proxy.substr(pos + 1));
  } catch (...) {
    return false;
  }
  return port > 0;
}
} // namespace ai_chat_sdk
