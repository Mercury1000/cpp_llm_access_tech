#include "../include/DeepSeekProvider.h"
#include <httplib.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/writer.h>

namespace ai_chat_sdk {
bool DeepSeekProvider::initModel(
    const std::map<std::string, std::string> &modelConfig) {

  auto it = modelConfig.find("api_key");
  if (it == modelConfig.end()) {
    ERR("DeepSeekProvider initModel api_key not found");
    return false;
  } else {
    _apiKey = it->second;
  }

  it = modelConfig.find("endpoint");
  if (it == modelConfig.end()) {
    _endpoint = "https://api.deepseek.com";
  } else {
    _endpoint = it->second;
  }
  _isAvailable = true;
  INF("DeepSeekProvider initModel success, endpoint: {}", _endpoint);
  return true;
}
// 检测模型是否有效
bool DeepSeekProvider::isAvailable() const { return _isAvailable; }
// 获取模型名称
std::string DeepSeekProvider::getModelName() const { return "deepseek-chat"; }
// 获取模型描述
std::string DeepSeekProvider::getModelDesc() const {
  return "一款实用性强、中文优化的通用对话助手，适合日常问答与创作";
}
// 发送消息 - 全量返回
std::string DeepSeekProvider::sendMessage(
    const std::vector<Message> &messages,
    const std::map<std::string, std::string> &requestParam) {
  // 1. 检测模型是否可用
  if (!isAvailable()) {
    ERR("DeepSeekProvider sendMessage model not available");
    return "";
  }

  // 2. 构造请求参数
  double temperature = 0.7;
  int maxTokens = 2048;
  if (requestParam.find("temperature") != requestParam.end()) {
    temperature = parseDouble(requestParam.at("temperature"));
  }
  if (requestParam.find("maxTokens") != requestParam.end()) {
    maxTokens = parseInt(requestParam.at("maxTokens"));
  }
  // 3.构造历史消息
  Json::Value messageArray(Json::arrayValue);
  for (auto &msg : messages) {
    Json::Value message(Json::objectValue);
    message["role"] = msg._role;
    message["content"] = msg._content;
    messageArray.append(message);
  }
  // 4. 构造请求体
  Json::Value requestBody(Json::objectValue);
  requestBody["model"] = getModelName();
  requestBody["messages"] = messageArray;
  requestBody["temperature"] = temperature;
  requestBody["max_tokens"] = maxTokens;
  // AI推理强度：请求未指定时不下发该字段（OpenAI 兼容的 reasoning_effort）
  auto itReasoning = requestParam.find("reasoning_effort");
  if (itReasoning != requestParam.end() && !itReasoning->second.empty()) {
    requestBody["reasoning_effort"] = itReasoning->second;
  }

  // 5. 序列化请求体
  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  std::string requestBodyStr = Json::writeString(builder, requestBody);
  INF("DeepSeekProvider sendMessage requestBody: {}", requestBodyStr);

  // 6. 使用httplib库构造HTTP客户端
  httplib::Client client(_endpoint.c_str());
  client.set_connection_timeout(30, 0); // 连接超时时间为30秒
  client.set_read_timeout(60, 0);       // 读取超时时间为60秒

  // 设置请求头
  httplib::Headers headers = {{"Authorization", "Bearer " + _apiKey},
                              {"Content-Type", "application/json"}};

  // 发送POST请求
  auto res = client.Post("/v1/chat/completions", headers, requestBodyStr,
                         "application/json");
  if (!res) {
    ERR("DeepSeekProvider sendMessage POST request failed");
    return "";
  }
  INF("DeepSeekProvider sendMessage POST request success, status : {}",
      res->status);
  INF("DeepSeekProvider sendMessage POST request success, body : {}",
      res->body);
  // 检测响应是否成功
  if (res->status != 200) {
    return "";
  }
  // 解析响应体
  Json::Value responseBody;
  Json::CharReaderBuilder readerBuilder;
  std::string parseError;
  std::istringstream responseStream(res->body);
  if (Json::parseFromStream(readerBuilder, responseStream, &responseBody,
                            &parseError)) {
    if (responseBody.isMember("choices") && responseBody["choices"].isArray() &&
        !responseBody["choices"].empty()) {
      std::string replyContent =
          responseBody["choices"][0]["message"]["content"].asString();
      INF("DeepSeekProvider response text: {}", replyContent);
      return replyContent;
    }
  }
  ERR("DeepSeekProvider sendMessage POST response body parse failed, error");
  return "";
}
std::string DeepSeekProvider::sendMessageStream(
    const std::vector<Message> &messages,
    const std::map<std::string, std::string> &requestParam,
    std::function<void(const std::string &, bool, bool)> callback) {

  // 1. 检测模型是否可用
  if (!isAvailable()) {
    ERR("DeepSeekProvider sendMessage model not available");
    return "";
  }

  // 2. 构造请求参数
  double temperature = 0.7;
  int maxTokens = 2048;
  if (requestParam.find("temperature") != requestParam.end()) {
    temperature = parseDouble(requestParam.at("temperature"));
  }
  if (requestParam.find("maxTokens") != requestParam.end()) {
    maxTokens = parseInt(requestParam.at("maxTokens"));
  }
  // 3.构造历史消息
  Json::Value messageArray(Json::arrayValue);
  for (auto &msg : messages) {
    Json::Value message(Json::objectValue);
    message["role"] = msg._role;
    message["content"] = msg._content;
    messageArray.append(message);
  }

  // 4. 构造请求体
  Json::Value requestBody(Json::objectValue);
  requestBody["model"] = getModelName();
  requestBody["messages"] = messageArray;
  requestBody["temperature"] = temperature;
  requestBody["max_tokens"] = maxTokens;
  requestBody["stream"] = true; // 不要忘记开启流式响应
  // AI推理强度：请求未指定时不下发该字段（OpenAI 兼容的 reasoning_effort）
  auto itReasoning = requestParam.find("reasoning_effort");
  if (itReasoning != requestParam.end() && !itReasoning->second.empty()) {
    requestBody["reasoning_effort"] = itReasoning->second;
  }
  // 5. 序列化请求体
  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  std::string requestBodyStr = Json::writeString(builder, requestBody);
  INF("DeepSeekProvider sendMessage requestBody: {}", requestBodyStr);

  // 设置请求头
  httplib::Headers headers = {{"Authorization", "Bearer " + _apiKey},
                              {"Content-Type", "application/json"},
                              {"Accept", "text/event-stream"}};

  // 创建请求对象
  httplib::Request req;
  req.path = "/v1/chat/completions";
  req.method = "POST";
  req.body = requestBodyStr;
  req.headers = headers;

  // 流式处理变量
  std::string buffer;        // 接收流式响应缓冲区
  bool isError = false;      // 标记响应是否成功
  std::string errmsg;        // 错误信息
  bool streamFinish = false; // 标记流式响应是否完成
  std::string fullResponse;  // 完整响应内容

  // 设置响应处理器
  req.response_handler = [&](const httplib::Response &res) {
    if (res.status != 200) {
      isError = true;
      errmsg = " status : " + std::to_string(res.status) + " " + res.body;
      return false; // 终止请求
    }
    return true; // 继续接收数据
  };

  // 设置数据接收处理器--解析流式响应的每个数据块
  req.content_receiver = [&](const char *data, size_t len, size_t offset,
                             size_t total) -> bool {
    if (isError) {
      return false;
    }
    // 追加数据到buffer
    buffer.append(data, len);
    INF("DeepSeekProvider sendMessageStream buffer: {}", buffer);
    // 处理数据块，注意每个数据块之间以\n\n分隔
    size_t pos = 0;
    while ((pos = buffer.find("\n\n")) != std::string::npos) {
      std::string chunk = buffer.substr(0, pos);
      buffer.erase(0, pos + 2); // 移除已处理的数据块

      // 解析该数据块中的有效数据
      // 处理空行和注释行, 注意以':'开头的行是注释行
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

        // 反序列化
        Json::CharReaderBuilder readerBuilder;
        Json::Value modelDataJson;
        std::string parseError;
        std::istringstream responseStream(modelResponse);
        if (Json::parseFromStream(readerBuilder, responseStream, &modelDataJson,
                                  &parseError)) {
          // 模型返回的json格式的数据现在就保存在modelDataJson
          if (modelDataJson.isMember("choices") &&
              modelDataJson["choices"].isArray() &&
              !modelDataJson["choices"].empty() &&
              modelDataJson["choices"][0].isMember("delta")) {
            const Json::Value &delta = modelDataJson["choices"][0]["delta"];

            // 思考链片段（reasoning_content）：单独回调供前端展示，不计入正文
            if (delta.isMember("reasoning_content") &&
                delta["reasoning_content"].isString()) {
              std::string reasoning = delta["reasoning_content"].asString();
              if (!reasoning.empty()) {
                callback(reasoning, true, false);
              }
            }

            // 正文片段（content），空片段（思考阶段/role块）不回调
            if (delta.isMember("content") && delta["content"].isString()) {
              std::string content = delta["content"].asString();
              if (!content.empty()) {
                fullResponse += content;
                // 将本次解析到的有效数据转给调用函数的用户使用 --callback
                callback(content, false, false);
              }
            }
          }
          // role 块 / usage 块等无增量内容，静默跳过
        } else {
          WRN("DeepSeekProvider sendMessageStream parse json failed, error: {}",
              parseError);
        }
      }
    }
    return true;
  };

  // 6. 使用httplib库构造HTTP客户端
  httplib::Client client(_endpoint.c_str());
  client.set_connection_timeout(30, 0); // 连接超时时间为30秒
  client.set_read_timeout(300, 0);      // 读取超时时间为300秒
  // 给模型发送请求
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
