#pragma once

#include "LLMProvider.h"

namespace ai_chat_sdk {

class OllamaLLMProvider : public LLMProvider {
public:
  OllamaLLMProvider() = default;
  ~OllamaLLMProvider() = default;
  virtual bool
  initModel(const std::map<std::string, std::string> &modelConfig) override;
  // 检测模型是否有效
  virtual bool isAvailable() const override;
  // 获取模型名称
  virtual std::string getModelName() const override;
  // 获取模型描述
  virtual std::string getModelDesc() const override;
  // 发送消息 - 全量返回
  virtual std::string
  sendMessage(const std::vector<Message> &messages,
              const std::map<std::string, std::string> &requestParam) override;
  // 发送消息 - 增量返回 - 流式响应
  virtual std::string sendMessageStream(
      const std::vector<Message> &messages,
      const std::map<std::string, std::string> &requestParam,
      std::function<void(const std::string &, bool, bool)> callback) override;

private:
  std::string _modelName;
  std::string _modelDesc;
};

} // namespace ai_chat_sdk
