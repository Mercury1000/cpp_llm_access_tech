#pragma once

#include "LLMProvider.h"

namespace ai_chat_sdk {
class ChatGPTProvider : public LLMProvider {
public:
  ChatGPTProvider() = default;
  ~ChatGPTProvider() = default;
  // 初始化模型
  bool
  initModel(const std::map<std::string, std::string> &modelConfig) override;
  // 检测模型是否有效
  bool isAvailable() const override;
  // 获取模型名称
  std::string getModelName() const override;
  // 获取模型描述
  std::string getModelDesc() const override;
  // 发送消息 - 全量返回
  std::string
  sendMessage(const std::vector<Message> &messages,
              const std::map<std::string, std::string> &requestParam) override;
  // 发送消息 - 增量返回 - 流式响应
  std::string sendMessageStream(
      const std::vector<Message> &messages,
      const std::map<std::string, std::string> &requestParam,
      std::function<void(const std::string &, bool, bool)> callback) override;
};
} // namespace ai_chat_sdk
