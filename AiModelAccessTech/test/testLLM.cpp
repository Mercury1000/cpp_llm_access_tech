#include "../sdk/include/ChatGPTProvider.h"
#include "../sdk/include/DeepSeekProvider.h"
#include "../sdk/include/GeminiProvider.h"
#include "../sdk/include/util/log.h"
#include <cstdlib>
#include <gtest/gtest.h>

#if 0
TEST(DeepSeekProvider, TestSendMessage) {
  auto provider = std::make_shared<ai_chat_sdk::DeepSeekProvider>();
  ASSERT_TRUE(provider != nullptr);
  std::map<std::string, std::string> config;
  const char *apikeyEnv = std::getenv("deepseek_apikey");
  if (!apikeyEnv) {
    FAIL() << "环境变量 deepseek_apikey 未设置，请先执行: export "
              "deepseek_apikey=你的密钥";
  }
  config["api_key"] = apikeyEnv;
  config["endpoint"] = "https://api.deepseek.com";
  provider->initModel(config);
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
  std::map<std::string, std::string> config;

  config["api_key"] = std::getenv("ChatGPT_transfer_apikey");
  config["endpoint"] = "https://apinexus.dpdns.org";
  provider->initModel(config);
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
#endif

TEST(GeminiProvider, TestSendMessage) {
  auto provider = std::make_shared<ai_chat_sdk::GeminiProvider>();
  ASSERT_TRUE(provider != nullptr);
  std::map<std::string, std::string> config;

  config["api_key"] = std::getenv("gemini_apikey");
  // config["endpoint"] = "https://mad.myddns.me";
  provider->initModel(config);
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

int main(int argc, char **argv) {

  mylog::log_init("LLMTest");
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
