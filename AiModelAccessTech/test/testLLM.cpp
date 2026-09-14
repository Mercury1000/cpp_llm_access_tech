#include "../sdk/include/ChatGPTProvider.h"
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
#endif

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

int main(int argc, char **argv) {

  mylog::log_init("LLMTest");
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
