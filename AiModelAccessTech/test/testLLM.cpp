#include "../sdk/include/ChatGPTProvider.h"
#include "../sdk/include/ChatSDK.h"
#include "../sdk/include/DeepSeekProvider.h"
#include "../sdk/include/GeminiProvider.h"
#include "../sdk/include/OllamaLLMProvider.h"
#include "../sdk/include/util/log.h"
#include <cstdlib>
#include <gtest/gtest.h>

#if 0
TEST(DeepSeekProvider, TestSendMessage) {
  auto provider = std::make_shared<ai_chat_sdk::DeepSeekProvider>();
  ASSERT_TRUE(provider != nullptr);
  std::map<std::string, std::string> modelParam;
  const char *apikeyEnv = std::getenv("deepseek_apikey");
  if (!apikeyEnv) {
    FAIL() << "环境变量 deepseek_apikey 未设置，请先执行: export "
              "deepseek_apikey=你的密钥";
  }
  modelParam["api_key"] = apikeyEnv;
  modelParam["endpoint"] = "https://api.deepseek.com";
  provider->initModel(modelParam);
  ASSERT_TRUE(provider->isAvailable());

  std::map<std::string, std::string> requestParam = {{"temperature", "0.7"},
                                                     {"maxTokens", "2048"}};
  std::vector<ai_chat_sdk::Message> messages;
  messages.push_back({"user", "你是谁？"});

  // std::string response = provider->sendMessage(messages, requestParam);

  auto callback = [&](const std::string &chunk, bool last) {
    if (!chunk.empty()) {
      INF("chunk: {}", chunk);
    }
    if (last) {
      INF("[DONE]");
    }
  };
  std::string fulldata =
      provider->sendMessageStream(messages, requestParam, callback);

  ASSERT_FALSE(fulldata.empty());
  INF("fulldata: {}", fulldata);
}

TEST(ChatGPTProvider, TestSendMessage) {
  auto provider = std::make_shared<ai_chat_sdk::ChatGPTProvider>();
  ASSERT_TRUE(provider != nullptr);
  std::map<std::string, std::string> modelParam;

  modelParam["api_key"] = std::getenv("ChatGPT_transfer_apikey");
  modelParam["endpoint"] = "https://apinexus.dpdns.org";
  provider->initModel(modelParam);
  ASSERT_TRUE(provider->isAvailable());

  std::map<std::string, std::string> requestParam = {
      {"temperature", "0.7"}, {"max_output_tokens", "2048"}};
  std::vector<ai_chat_sdk::Message> messages;
  messages.push_back({"user", "你是谁？"});
  // std::string response = provider->sendMessage(messages, requestParam);
  // ASSERT_FALSE(response.empty());
  auto callback = [&](const std::string &chunk, bool last) {
    if (!chunk.empty()) {
      INF("chunk: {}", chunk);
    }
    if (last) {
      INF("[DONE]");
    }
  };
  std::string fulldata =
      provider->sendMessageStream(messages, requestParam, callback);

  ASSERT_FALSE(fulldata.empty());
  INF("fulldata: {}", fulldata);
}

TEST(GeminiProvider, TestSendMessage) {
  auto provider = std::make_shared<ai_chat_sdk::GeminiProvider>();
  ASSERT_TRUE(provider != nullptr);
  std::map<std::string, std::string> modelParam;

  modelParam["api_key"] = std::getenv("gemini_apikey");
  // modelParam["endpoint"] = "https://mad.myddns.me";
  provider->initModel(modelParam);
  ASSERT_TRUE(provider->isAvailable());

  std::map<std::string, std::string> requestParam = {{"temperature", "0.7"},
                                                     {"max_tokens", "2048"}};
  std::vector<ai_chat_sdk::Message> messages;
  messages.push_back({"user", "你是谁？"});
  // std::string response = provider->sendMessage(messages, requestParam);
  // ASSERT_FALSE(response.empty());
  auto callback = [&](const std::string &chunk, bool last) {
    if (!chunk.empty()) {
      INF("chunk: {}", chunk);
    }
    if (last) {
      INF("[DONE]");
    }
  };
  std::string fulldata =
      provider->sendMessageStream(messages, requestParam, callback);

  ASSERT_FALSE(fulldata.empty());
  INF("fulldata: {}", fulldata);
}

TEST(OllamaLLMProvider, TestSendMessage) {
  auto provider = std::make_shared<ai_chat_sdk::OllamaLLMProvider>();
  ASSERT_TRUE(provider != nullptr);
  std::map<std::string, std::string> modelParam;

  modelParam["model_name"] = "deepseek-r1:1.5b";
  modelParam["model_desc"] =
      "本地部署deepseek-r1:1.5b模型，采用专家混合架构，专注于深度理解与推理";
  modelParam["endpoint"] = "http://192.168.1.243:11434";

  provider->initModel(modelParam);
  ASSERT_TRUE(provider->isAvailable());

  std::map<std::string, std::string> requestParam = {{"temperature", "0.7"},
                                                     {"maxTokens", "2048"}};
  std::vector<ai_chat_sdk::Message> messages;
  messages.push_back({"user", "你是谁？"});
  // std::string response = provider->sendMessage(messages, requestParam);
  // ASSERT_FALSE(response.empty());

  auto callback = [&](const std::string &chunk, bool last) {
    if (!chunk.empty()) {
      INF("chunk: {}", chunk);
    }
    if (last) {
      INF("[DONE]");
    }
  };
  std::string fulldata =
      provider->sendMessageStream(messages, requestParam, callback);

  ASSERT_FALSE(fulldata.empty());
  INF("fulldata: {}", fulldata);
}
#endif

TEST(ChatSDK, TestSendMessage) {
  auto sdk = std::make_shared<ai_chat_sdk::ChatSDK>();
  ASSERT_TRUE(sdk != nullptr);

  auto deepseekConfig = std::make_shared<ai_chat_sdk::APIConfig>();
  ASSERT_TRUE(deepseekConfig != nullptr);
  deepseekConfig->_modelName = "deepseek-chat";
  deepseekConfig->_apiKey = std::getenv("deepseek_apikey");
  ASSERT_FALSE(deepseekConfig->_apiKey.empty());
  deepseekConfig->_maxTokens = 2048;
  deepseekConfig->_temperature = 0.7;

  auto chatgptConfig = std::make_shared<ai_chat_sdk::APIConfig>();
  ASSERT_TRUE(chatgptConfig != nullptr);
  chatgptConfig->_modelName = "gpt-5.5";
  chatgptConfig->_endpoint = "https://apinexus.dpdns.org";
  chatgptConfig->_apiKey = std::getenv("ChatGPT_transfer_apikey");
  ASSERT_FALSE(chatgptConfig->_apiKey.empty());
  chatgptConfig->_maxTokens = 2048;
  chatgptConfig->_temperature = 0.7;

  auto geminiConfig = std::make_shared<ai_chat_sdk::APIConfig>();
  ASSERT_TRUE(geminiConfig != nullptr);
  geminiConfig->_modelName = "gemini-3.6-flash";
  geminiConfig->_apiKey = std::getenv("gemini_apikey");
  ASSERT_FALSE(geminiConfig->_apiKey.empty());
  geminiConfig->_maxTokens = 2048;
  geminiConfig->_temperature = 0.7;

  auto ollamaConfig = std::make_shared<ai_chat_sdk::OllamaConfig>();
  ASSERT_TRUE(ollamaConfig != nullptr);
  ollamaConfig->_modelName = "deepseek-r1:1.5b";
  ollamaConfig->_modelDesc =
      "本地部署deepseek-r1:1.5b模型，采用专家混合架构，专注于深度理解与推理";
  ollamaConfig->_endpoint = "http://192.168.1.243:11434";
  ollamaConfig->_maxTokens = 2048;
  ollamaConfig->_temperature = 0.7;

  bool ret = sdk->initModels(
      {deepseekConfig, chatgptConfig, geminiConfig, ollamaConfig});
  ASSERT_TRUE(ret);

  // 创建会话
  std::string sessionId = sdk->createSession(ollamaConfig->_modelName);
  ASSERT_FALSE(sessionId.empty());

  // 发送消息
  std::string message;
  std::cout << "请输入消息: ";
  std::getline(std::cin, message);
  auto response = sdk->sendMessage(sessionId, message);
  ASSERT_FALSE(response.empty());

  std::cout << "请输入消息: ";
  std::getline(std::cin, message);
  response = sdk->sendMessage(sessionId, message);
  ASSERT_FALSE(response.empty());

  // 获取会话历史消息
  auto messages = sdk->_sessionManager.getHistoryMessages(sessionId);
  for (const auto &msg : messages) {
    std::cout << msg._role << ": " << msg._content << std::endl;
  }
  ASSERT_FALSE(messages.empty());
}

int main(int argc, char **argv) {

  mylog::log_init("LLMTest");
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
