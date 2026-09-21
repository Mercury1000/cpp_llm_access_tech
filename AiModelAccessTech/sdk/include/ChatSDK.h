#pragma once
#include "LLMManager.h"
#include "SessionManager.h"

namespace ai_chat_sdk {

class ChatSDK {
public:
  // 初始化模型
  bool initModels(const std::vector<std::shared_ptr<Config>> &configs);
  // 创建会话
  std::string createSession(const std::string &modelname);
  // 获取指定会话
  std::shared_ptr<Session> getSession(const std::string &sessionid);
  // 获取会话列表
  std::vector<std::string> getSessionList() const;
  // 删除会话
  bool deleteSession(const std::string &sessionid);
  // 获取可用模型列表
  std::vector<ModelInfo> getAvailableModels() const;

  // 发送消息 - 全量返回
  std::string sendMessage(const std::string &sessionId,
                          const std::string &message,
                          const std::string &reasoningEffort = "");
  // 发送消息 - 流式返回
  // callback(chunk, isReasoning, last)：isReasoning=true 表示模型思考链片段
  std::string
  sendMessageStream(const std::string &sessionId, const std::string &message,
                    std::function<void(const std::string &, bool, bool)>
                        callback,
                    const std::string &reasoningEffort = "");

private:
  // 注册所支持的模型
  bool registerAllProvider(const std::vector<std::shared_ptr<Config>> &configs);
  // 初始化所支持的模型
  bool initAllProvider(const std::vector<std::shared_ptr<Config>> &configs);
  // 初始化云端大模型
  bool initAPIModelProvider(const std::string &modelname,
                            const std::shared_ptr<APIConfig> &apiConfig);
  // 初始化Ollama本地模型
  bool
  initOllamaModelProvider(const std::string &modelName,
                          const std::shared_ptr<OllamaConfig> &ollamaConfig);

private:
  bool _initialized = false;
  std::unordered_map<std::string, std::shared_ptr<Config>> _modelConfigs;
  LLMManager _llmManager;

public:
  SessionManager _sessionManager;
};

} // namespace ai_chat_sdk
