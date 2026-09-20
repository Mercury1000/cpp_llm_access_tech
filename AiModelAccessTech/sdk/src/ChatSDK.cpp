#include "../include/ChatSDK.h"
#include "../include/ChatGPTProvider.h"
#include "../include/DeepSeekProvider.h"
#include "../include/GeminiProvider.h"
#include "../include/OllamaLLMProvider.h"
#include <unordered_set>

namespace ai_chat_sdk {

bool ChatSDK::initModels(const std::vector<std::shared_ptr<Config>> &configs) {

  if (!registerAllProvider(configs) || !initAllProvider(configs)) {
    return false;
  }
  _initialized = true;
  return true;
}

bool ChatSDK::registerAllProvider(
    const std::vector<std::shared_ptr<Config>> &configs) {
  // deepseek-chat
  if (!_llmManager.isModelAvailable("deepseek-chat")) {
    auto provider = std::make_unique<DeepSeekProvider>();
    if (!_llmManager.registerProvider("deepseek-chat", std::move(provider))) {
      return false;
    }
    INF(" deepseek-chat Provider register success");
  }
  // gpt-5.5
  if (!_llmManager.isModelAvailable("gpt-5.5")) {
    auto provider = std::make_unique<ChatGPTProvider>();
    if (!_llmManager.registerProvider("gpt-5.5", std::move(provider))) {
      return false;
    }
    INF(" gpt-5.5 Provider register success");
  }
  // gemini-3.6-flash
  if (!_llmManager.isModelAvailable("gemini-3.6-flash")) {
    auto provider = std::make_unique<GeminiProvider>();
    if (!_llmManager.registerProvider("gemini-3.6-flash",
                                      std::move(provider))) {
      return false;
    }
    INF(" gemini-3.6-flash Provider register success");
  }
  // ollama接入本地模型 ----模型信息需要用户传递 configs
  std::unordered_set<std::string> ollamaModelNames;
  for (auto &config : configs) {
    auto ollamaConfig = std::dynamic_pointer_cast<OllamaConfig>(config);
    if (ollamaConfig) {
      if (ollamaModelNames.find(ollamaConfig->_modelName) ==
          ollamaModelNames.end()) {
        ollamaModelNames.insert(ollamaConfig->_modelName);
        auto provider = std::make_unique<OllamaLLMProvider>();
        if (!_llmManager.registerProvider(ollamaConfig->_modelName,
                                          std::move(provider))) {
          return false;
        }
        INF(" ollama model :" + ollamaConfig->_modelName +
            " Provider register success");
      }
    }
  }
  return true;
}

bool ChatSDK::initAllProvider(
    const std::vector<std::shared_ptr<Config>> &configs) {

  for (auto &config : configs) {
    if (auto apiConfig = std::dynamic_pointer_cast<APIConfig>(config)) {
      if (apiConfig->_modelName == "deepseek-chat" ||
          apiConfig->_modelName == "gpt-5.5" ||
          apiConfig->_modelName == "gemini-3.6-flash") {
        initAPIModelProvider(apiConfig->_modelName, apiConfig);
      } else {
        ERR(" Model {} is not support", apiConfig->_modelName);
        return false;
      }
    } else if (auto ollamaConfig =
                   std::dynamic_pointer_cast<OllamaConfig>(config)) {
      initOllamaModelProvider(ollamaConfig->_modelName, ollamaConfig);
    } else {
      ERR("Invalid Config");
      return false;
    }
  }
  return true;
}

bool ChatSDK::initAPIModelProvider(
    const std::string &modelname, const std::shared_ptr<APIConfig> &apiConfig) {

  // 参数检测
  if (modelname.empty()) {
    ERR(" ChatSDK::initAPIModelProvider: modelname is empty");
    return false;
  }
  if (apiConfig->_apiKey.empty()) {
    ERR(" ChatSDK::initAPIModelProvider: apiKey is empty");
    return false;
  }

  if (_llmManager.isModelAvailable(modelname)) {
    INF(" ChatSDK::initAPIModelProvider: model {} is already available",
        modelname);
    return true;
  }

  std::map<std::string, std::string> modelParams;
  modelParams["api_key"] = apiConfig->_apiKey;

  // 可选参数
  if (!apiConfig->_endpoint.empty())
    modelParams["endpoint"] = apiConfig->_endpoint;
  // 可选参数：HTTP代理（host:port 格式，为空表示不走代理）
  if (!apiConfig->_proxy.empty())
    modelParams["proxy"] = apiConfig->_proxy;

  if (!_llmManager.initModel(modelname, modelParams)) {
    ERR(" ChatSDK::initAPIModelProvider: initModel {} failed", modelname);
    return false;
  }
  _modelConfigs[modelname] = apiConfig;
  INF(" ChatSDK::initAPIModelProvider: initModel {} successed", modelname);
  return true;
}

bool ChatSDK::initOllamaModelProvider(
    const std::string &modelName,
    const std::shared_ptr<OllamaConfig> &ollamaConfig) {

  // 参数检测
  if (modelName.empty()) {
    ERR("ChatSDK::initOllamaModelProviders: modelName is empty");
    return false;
  }
  if (!ollamaConfig || ollamaConfig->_endpoint.empty()) {
    ERR("ChatSDK::initOllamaModelProviders: endpoint is empty");
    return false;
  }

  // 初始化模型提供者
  if (_llmManager.isModelAvailable(modelName)) {
    INF("ChatSDK::initOllamaModelProviders: model {} is already available",
        modelName);
    return true;
  }

  // 初始化模型
  std::map<std::string, std::string> modelParams;
  modelParams["model_name"] = modelName;
  modelParams["model_desc"] = ollamaConfig->_modelDesc;
  modelParams["endpoint"] = ollamaConfig->_endpoint;
  if (!_llmManager.initModel(modelName, modelParams)) {
    ERR("ChatSDK::initOllamaModelProviders: init model {} failed", modelName);
    return false;
  }

  // 模型配置
  _modelConfigs[modelName] = ollamaConfig;
  INF("ChatSDK::initOllamaModelProviders: model {} init successed", modelName);
  return true;
}

// 创建会话
std::string ChatSDK::createSession(const std::string &modelname) {

  if (!_initialized) {
    ERR(" ChatSDK::createSession: not initialized");
    return "";
  }

  auto sessionId = _sessionManager.createSession(modelname);
  if (sessionId.empty()) {
    ERR(" ChatSDK::createSession: createSession failed");
    return "";
  }
  INF(" ChatSDK::createSession: createSession successed, sessionId: {}",
      sessionId);
  return sessionId;
}
// 获取指定会话
std::shared_ptr<Session> ChatSDK::getSession(const std::string &sessionid) {
  if (!_initialized) {
    ERR(" ChatSDK::getSession: not initialized");
    return nullptr;
  }
  return _sessionManager.getSession(sessionid);
}

// 获取会话列表
std::vector<std::string> ChatSDK::getSessionList() const {
  if (!_initialized) {
    ERR(" ChatSDK::getSessionList: not initialized");
    return {};
  }
  return _sessionManager.getSessionList();
}
// 删除会话
bool ChatSDK::deleteSession(const std::string &sessionid) {
  if (!_initialized) {
    ERR(" ChatSDK::deleteSession: not initialized");
    return false;
  }
  return _sessionManager.deleteSession(sessionid);
}
// 获取可用模型列表
std::vector<ModelInfo> ChatSDK::getAvailableModels() const {
  if (!_initialized) {
    ERR(" ChatSDK::getAvailableModels: not initialized");
    return {};
  }
  return _llmManager.getAvailableModels();
}

// 发送消息 - 全量返回
std::string ChatSDK::sendMessage(const std::string &sessionId,
                                 const std::string &message,
                                 const std::string &reasoningEffort) {
  if (!_initialized) {
    ERR(" ChatSDK::sendMessage: not initialized");
    return "";
  }

  // 获取会话
  auto session = _sessionManager.getSession(sessionId);
  if (!session) {
    ERR(" ChatSDK::sendMessage: session {} not found", sessionId);
    return "";
  }

  Message usermessage("user", message);
  _sessionManager.addMessage(sessionId, usermessage);
  auto HistoryMessages = _sessionManager.getHistoryMessages(sessionId);

  auto it = _modelConfigs.find(session->_modelName);
  if (it == _modelConfigs.end()) {
    ERR(" ChatSDK::sendMessage: model {} not found", session->_modelName);
    return "";
  }

  std::map<std::string, std::string> requestParam;
  requestParam["temperature"] = std::to_string(it->second->_temperature);
  requestParam["maxTokens"] = std::to_string(it->second->_maxTokens);
  // 可选参数：AI推理强度（low/medium/high，为空表示使用模型默认）
  if (!reasoningEffort.empty())
    requestParam["reasoning_effort"] = reasoningEffort;

  auto response = _llmManager.sendMessage(session->_modelName, HistoryMessages,
                                          requestParam);
  if (response.empty()) {
    ERR(" ChatSDK::sendMessage: sendMessage to {} failed", session->_modelName);
    return "";
  }

  Message assistantmessage("assistant", response);
  _sessionManager.addMessage(sessionId, assistantmessage);
  _sessionManager.updateSessionTimestamp(sessionId);
  INF(" ChatSDK::sendMessage: sendMessage to {} successed",
      session->_modelName);
  return response;
}

// 发送消息 - 流式返回
std::string ChatSDK::sendMessageStream(
    const std::string &sessionId, const std::string &message,
    std::function<void(const std::string &, bool, bool)> callback,
    const std::string &reasoningEffort) {
  if (!_initialized) {
    ERR(" ChatSDK::sendMessageStream: not initialized");
    return "";
  }
  // 获取会话
  auto session = _sessionManager.getSession(sessionId);
  if (!session) {
    ERR(" ChatSDK::sendMessageStream: session {} not found", sessionId);
    return "";
  }

  Message usermessage("user", message);
  _sessionManager.addMessage(sessionId, usermessage);
  auto HistoryMessages = _sessionManager.getHistoryMessages(sessionId);
  auto it = _modelConfigs.find(session->_modelName);
  if (it == _modelConfigs.end()) {
    ERR(" ChatSDK::sendMessageStream: model {} not found", session->_modelName);
    return "";
  }

  std::map<std::string, std::string> requestParam;
  requestParam["temperature"] = std::to_string(it->second->_temperature);
  requestParam["maxTokens"] = std::to_string(it->second->_maxTokens);
  // 可选参数：AI推理强度（low/medium/high，为空表示使用模型默认）
  if (!reasoningEffort.empty())
    requestParam["reasoning_effort"] = reasoningEffort;

  auto response = _llmManager.sendMessageStream(
      session->_modelName, HistoryMessages, requestParam, callback);
  if (response.empty()) {
    ERR(" ChatSDK::sendMessageStream: sendMessageStream to {} failed",
        session->_modelName);
    return "";
  }

  Message assistantmessage("assistant", response);
  _sessionManager.addMessage(sessionId, assistantmessage);
  _sessionManager.updateSessionTimestamp(sessionId);
  INF(" ChatSDK::sendMessageStream: sendMessageStream to {} successed",
      session->_modelName);
  return response;
}
} // namespace ai_chat_sdk
