#include "../include/GeminiProvider.h"
#include <httplib.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/writer.h>

namespace ai_chat_sdk {

bool GeminiProvider::initModel(
    const std::map<std::string, std::string> &modelConfig) {
  auto it = modelConfig.find("api_key");
  if (it == modelConfig.end()) {
    ERR("GeminiProvider initModel api_key not found");
    return false;
  } else {
    _apiKey = it->second;
  }
  it = modelConfig.find("endpoint");
  if (it == modelConfig.end()) {
    _endpoint = "https://generativelanguage.googleapis.com";
  } else {
    _endpoint = it->second;
  }
  // 可选参数：HTTP代理（host:port 格式）
  it = modelConfig.find("proxy");
  if (it != modelConfig.end()) {
    _proxyHost.clear();
    _proxyPort = 0;
    parseProxy(it->second, _proxyHost, _proxyPort);
  }
  _isAvailable = true;
  INF("GeminiProvider initModel success, endpoint: {}", _endpoint);
  return true;
}
// 检测模型是否有效
bool GeminiProvider::isAvailable() const { return _isAvailable; }
// 获取模型名称
std::string GeminiProvider::getModelName() const { return "gemini-3.6-flash"; }
// 获取模型描述
std::string GeminiProvider::getModelDesc() const {
  return "Gemini 3.6 Flash 是 Google 于 2026 年 7 "
         "月推出的“主力”模型，定位是高效、低成本，专为智能体时代设计，在代码生"
         "成、智能体执行和空间推理方面表现突出";
}

std::string GeminiProvider::sendMessage(
    const std::vector<Message> &messages,
    const std::map<std::string, std::string> &requestParam) {
  // 1. 检测模型是否可用
  if (!isAvailable()) {
    ERR("GeminiProvider sendMessage model not available");
    return "";
  }
  // 2. 构造请求参数
  double temperature = 0.7;
  int max_tokens = 2048;
  if (requestParam.find("temperature") != requestParam.end()) {
    temperature = parseDouble(requestParam.at("temperature"));
  }
  if (requestParam.find("maxTokens") != requestParam.end()) {
    max_tokens = parseInt(requestParam.at("maxTokens"));
  }
  // 创建历史消息
  Json::Value messageArray(Json::arrayValue);
  for (auto &msg : messages) {
    Json::Value message(Json::objectValue);
    message["role"] = msg._role;
    message["content"] = msg._content;
    messageArray.append(message);
  }
  // 构造请求体
  Json::Value requestBody;
  requestBody["model"] = getModelName();
  requestBody["messages"] = messageArray;
  requestBody["temperature"] = temperature;
  requestBody["max_tokens"] = max_tokens;
  // AI推理强度：请求未指定时不下发该字段（OpenAI 兼容的 reasoning_effort）
  auto itReasoning = requestParam.find("reasoning_effort");
  if (itReasoning != requestParam.end() && !itReasoning->second.empty()) {
    requestBody["reasoning_effort"] = itReasoning->second;
  }

  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  std::string requestBodyStr = Json::writeString(builder, requestBody);

  // 构建请求头
  httplib::Headers headers = {
      {"Authorization", "Bearer " + _apiKey},
      {"Content-Type", "application/json"},
  };

  // 创建http客户端
  httplib::Client client(_endpoint.c_str());
  client.set_connection_timeout(30, 0); // 连接超时时间为30秒
  client.set_read_timeout(60, 0);       // 读取超时时间为60秒
  // 代理可配置：仅配置了代理地址和端口时才启用
  if (!_proxyHost.empty() && _proxyPort > 0) {
    client.set_proxy(_proxyHost, _proxyPort);
  }

  // 发送POST请求
  auto result = client.Post("/v1beta/openai/chat/completions", headers,
                            requestBodyStr, "application/json");
  if (!result) {
    ERR("GeminiProvider sendMessage POST request failed:{}",
        httplib::to_string(result.error()));
    return "";
  }

  // 反序列化
  Json::Value responseBody;
  Json::CharReaderBuilder readerBuilder;
  std::string parseError;
  std::istringstream responseStream(result->body);
  if (Json::parseFromStream(readerBuilder, responseStream, &responseBody,
                            &parseError)) {
    if (responseBody.isMember("choices") && responseBody["choices"].isArray() &&
        !responseBody["choices"].empty()) {
      std::string replyContent =
          responseBody["choices"][0]["message"]["content"].asString();
      INF("GeminiProvider response text: {}", replyContent);
      return replyContent;
    }
  }
  ERR("GeminiProvider sendMessage parse response failed:{}", parseError);
  return "";
}
// 发送消息 - 增量返回 - 流式响应
std::string GeminiProvider::sendMessageStream(
    const std::vector<Message> &messages,
    const std::map<std::string, std::string> &requestParam,
    std::function<void(const std::string &, bool, bool)> callback) {
  // 1. 检测模型是否可用
  if (!isAvailable()) {
    ERR("GeminiProvider sendMessage model not available");
    return "";
  }
  // 2. 构造请求参数
  double temperature = 0.7;
  int max_tokens = 2048;
  if (requestParam.find("temperature") != requestParam.end()) {
    temperature = parseDouble(requestParam.at("temperature"));
  }
  if (requestParam.find("maxTokens") != requestParam.end()) {
    max_tokens = parseInt(requestParam.at("maxTokens"));
  }
  // 创建历史消息
  Json::Value messageArray(Json::arrayValue);
  for (auto &msg : messages) {
    Json::Value message(Json::objectValue);
    message["role"] = msg._role;
    message["content"] = msg._content;
    messageArray.append(message);
  }
  // 构造请求体
  Json::Value requestBody;
  requestBody["model"] = getModelName();
  requestBody["messages"] = messageArray;
  requestBody["temperature"] = temperature;
  requestBody["max_tokens"] = max_tokens;
  requestBody["stream"] = true;
  // AI推理强度：请求未指定时不下发该字段（OpenAI 兼容的 reasoning_effort）
  auto itReasoning = requestParam.find("reasoning_effort");
  if (itReasoning != requestParam.end() && !itReasoning->second.empty()) {
    requestBody["reasoning_effort"] = itReasoning->second;
  }

  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  std::string requestBodyStr = Json::writeString(builder, requestBody);

  // 构建请求头
  httplib::Headers headers = {{"Authorization", "Bearer " + _apiKey},
                              {"Content-Type", "application/json"},
                              {"Accept", "text/event-stream"}};

  // 流式处理相关变量
  std::string buffer;
  bool isError = false;
  std::string errmsg;
  bool streamFinish = false;
  std::string fullResponse;

  // 构造请求对象
  httplib::Request req;
  req.method = "POST";
  req.path = "/v1beta/openai/chat/completions";
  req.body = requestBodyStr;
  req.headers = headers;

  // 3.设置响应处理器
  req.response_handler = [&](const httplib::Response &res) {
    if (res.status != 200) {
      isError = true;
      errmsg = " status : " + std::to_string(res.status) + " " + res.body;
      return false; // 终止请求
    }
    return true; // 继续接收数据
  };
  // 4. 设置内容接收处理器
  req.content_receiver = [&](const char *data, size_t len, size_t offset,
                             size_t total) {
    if (isError) {
      return false;
    }
    // 追加数据到buffer
    buffer.append(data, len);
    INF("GeminiProvider sendMessageStream buffer: {}", buffer);

    size_t pos = 0;
    while ((pos = buffer.find("\n\n")) != std::string::npos) {
      std::string chunk = buffer.substr(0, pos);
      buffer.erase(0, pos + 2); // 移除已处理的数据块

      if (chunk.empty() || chunk[0] == ':') {
        continue;
      }
      if (chunk.compare(0, 6, "data: ") == 0) {
        std::string modelResponse = chunk.substr(6);

        if (modelResponse == "[DONE]") {
          streamFinish = true;
          callback("", false, true);
          return true;
        }

        // 对返回数据进行反序列化
        Json::Value responseBody;
        Json::CharReaderBuilder readerBuilder;
        std::string parseError;
        std::istringstream responseStream(modelResponse);
        if (Json::parseFromStream(readerBuilder, responseStream, &responseBody,
                                  &parseError)) {
          if (responseBody.isMember("choices") &&
              responseBody["choices"].isArray() &&
              !responseBody["choices"].empty() &&
              responseBody["choices"][0].isMember("delta")) {
            const Json::Value &delta = responseBody["choices"][0]["delta"];

            // 思考链片段：OpenAI 兼容层字段 reasoning_content（部分网关为 reasoning）
            std::string reasoning;
            if (delta.isMember("reasoning_content") &&
                delta["reasoning_content"].isString()) {
              reasoning = delta["reasoning_content"].asString();
            } else if (delta.isMember("reasoning") &&
                       delta["reasoning"].isString()) {
              reasoning = delta["reasoning"].asString();
            }
            if (!reasoning.empty()) {
              callback(reasoning, true, false);
            }

            // 正文片段，空片段（思考阶段/role块）不回调
            if (delta.isMember("content") && delta["content"].isString()) {
              std::string replyContent = delta["content"].asString();
              if (!replyContent.empty()) {
                INF("GeminiProvider response text: {}", replyContent);
                fullResponse += replyContent;
                callback(replyContent, false, false);
              }
            }
          }
        } else {
          WRN("GeminiProvider sendMessageStream parse response failed:{}",
              parseError);
        }
      }
    }
    return true;
  };

  // 5. 创建http客户端
  httplib::Client client(_endpoint.c_str());
  client.set_connection_timeout(30, 0); // 连接超时时间为30秒
  client.set_read_timeout(300, 0);      // 读取超时时间为300秒
  // 代理可配置：仅配置了代理地址和端口时才启用
  if (!_proxyHost.empty() && _proxyPort > 0) {
    client.set_proxy(_proxyHost, _proxyPort);
  }

  // 6. 给模型发送请求
  auto result = client.send(req);
  // 请求发送失败，出现网络问题，比如DNS解析失败、连接超时
  if (!result) {
    ERR("Network error: {}", to_string(result.error()));
    return "";
  }

  if (!streamFinish) {
    WRN("stream ended without [DONE] marker");
    callback("", false, true);
  }

  return fullResponse;
}

} // namespace ai_chat_sdk