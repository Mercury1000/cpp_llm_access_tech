#include "../include/LLMManager.h"

namespace ai_chat_sdk {

// 注册LLM提供者
bool LLMManager::registerProvider(const std::string &modelName,
                                  std::unique_ptr<LLMProvider> provider) {
  // 参数检测
  if (!provider) {
    ERR("cannot register nullptr provider, modelName = {}", modelName);
    return false;
  }
  // 把proveider管理权交给LLMManager管理
  _providers[modelName] = std::move(provider);
  // 添加模型信息
  _modelInfos[modelName] = ModelInfo(modelName);
  // 模型注册成功
  INF("register provider success, modelName = {}", modelName);
  return true;
}
// 初始化指定模型
bool LLMManager::initModel(
    const std::string &modelName,
    const std::map<std::string, std::string> &modelParam) {
  // 检测模型是否注册
  auto it = _providers.find(modelName);
  if (it == _providers.end()) {
    ERR("model provider not found, modelName = {}", modelName);
    return false;
  }

  bool isSuccess = it->second->initModel(modelParam);
  if (!isSuccess) {
    ERR("init model failed, modelName = {}", modelName);
  } else {
    INF("init model success, modelName = {}", modelName);
    _modelInfos[modelName]._modelDesc = it->second->getModelDesc();
    _modelInfos[modelName]._isAvailable = true;
  }

  return isSuccess;
}
// 获取可用模型
std::vector<ModelInfo> LLMManager::getAvailableModels() const {
  // 过滤出可用的模型
  std::vector<ModelInfo> models;
  for (auto &pair : _modelInfos) {
    if (pair.second._isAvailable) {
      models.push_back(pair.second);
    }
  }
  return models;
}
// 检查模型是否可用
bool LLMManager::isModelAvailable(const std::string &modelName) const {
  auto model = _modelInfos.find(modelName);
  if (model == _modelInfos.end()) {
    return false;
  }
  return model->second._isAvailable;
}
// 发送消息给指定模型
std::string LLMManager::sendMessage(
    const std::string &modelName, const std::vector<Message> &messages,
    const std::map<std::string, std::string> &requestParam) {
  if (!isModelAvailable(modelName)) {
    ERR("Model {} is not available", modelName);
    return "";
  }
  return _providers[modelName]->sendMessage(messages, requestParam);
}
// 发送消息流给指定模型
std::string LLMManager::sendMessageStream(
    const std::string &modelName, const std::vector<Message> &messages,
    const std::map<std::string, std::string> &requestParam,
    std::function<void(const std::string &, bool, bool)> &callback) {
  if (!isModelAvailable(modelName)) {
    ERR("Model {} is not available", modelName);
    return "";
  }
  return _providers[modelName]->sendMessageStream(messages, requestParam,
                                                  callback);
}

} // namespace ai_chat_sdk
