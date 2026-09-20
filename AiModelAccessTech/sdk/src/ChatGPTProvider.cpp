#include "../include/ChatGPTProvider.h"
#include <httplib.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/value.h>
#include <jsoncpp/json/writer.h>
#include <sstream>

namespace ai_chat_sdk {
bool ChatGPTProvider::initModel(
    const std::map<std::string, std::string> &modelConfig) {

  auto it = modelConfig.find("api_key");
  if (it == modelConfig.end()) {
    ERR("ChatGPTProvider initModel api_key not found");
    return false;
  } else {
    _apiKey = it->second;
  }

  it = modelConfig.find("endpoint");
  if (it == modelConfig.end()) {
    _endpoint = "https://api.openai.com";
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
  INF("ChatGPTProvider initModel success, endpoint: {}", _endpoint);
  return true;
}
// 检测模型是否有效
bool ChatGPTProvider::isAvailable() const { return _isAvailable; }
// 获取模型名称
std::string ChatGPTProvider::getModelName() const { return "gpt-5.5"; }
// 获取模型描述
std::string ChatGPTProvider::getModelDesc() const {
  return "GPT-5.5 是 OpenAI 于 2026 年 4 "
         "月发布的前沿模型，定位为当时最强的智能体编程与知识工作模型";
}

std::string ChatGPTProvider::sendMessage(
    const std::vector<Message> &messages,
    const std::map<std::string, std::string> &requestParam) {

  // 1. 检测模型是否可用
  if (!isAvailable()) {
    ERR("ChatGPTProvider sendMessage model not available");
    return "";
  }
  // 2. 构造请求参数
  double temperature = 0.7;
  int max_output_tokens = 2048;
  if (requestParam.find("temperature") != requestParam.end()) {
    temperature = parseDouble(requestParam.at("temperature"));
  }
  if (requestParam.find("maxTokens") != requestParam.end()) {
    max_output_tokens = parseInt(requestParam.at("maxTokens"));
  }

  // 创建历史消息
  Json::Value messageArray(Json::arrayValue);
  for (auto &msg : messages) {
    Json::Value message(Json::objectValue);
    message["role"] = msg._role;
    message["content"] = msg._content;
    messageArray.append(message);
  }
  // 推理等级：请求未指定推理强度时保持 none（不推理）
  auto itReasoning = requestParam.find("reasoning_effort");
  std::string reasoningEffort =
      (itReasoning != requestParam.end() && !itReasoning->second.empty())
          ? itReasoning->second
          : "";
  Json::Value reasoning;
  reasoning["effort"] = reasoningEffort.empty() ? "none" : reasoningEffort;

  // 构建请求头
  httplib::Headers headers = {
      {"Authorization", "Bearer " + _apiKey}
      //{"Content-Type", "application/json"},
  };
  // 构建请求体
  Json::Value requestBody;
  requestBody["model"] = getModelName();
  requestBody["input"] = messageArray;
  requestBody["temperature"] = temperature;
  requestBody["max_output_tokens"] = max_output_tokens;
  requestBody["reasoning"] = reasoning;

  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  std::string requestBodyStr = Json::writeString(builder, requestBody);

  // 3. 使用httplib库构造HTTP客户端
  httplib::Client client(_endpoint.c_str());
  client.set_connection_timeout(30, 0); // 连接超时时间为30秒
  client.set_read_timeout(60, 0);       // 读取超时时间为60秒
  // 代理可配置：仅配置了代理地址和端口时才启用
  if (!_proxyHost.empty() && _proxyPort > 0) {
    client.set_proxy(_proxyHost, _proxyPort);
  }

  // 发送POST请求
  auto res =
      client.Post("/v1/responses", headers, requestBodyStr, "application/json");
  if (!res) {
    ERR("ChatGPTProvider sendMessage POST request failed:{}",
        httplib::to_string(res.error()));
    return "";
  }
  INF("ChatGPTProvider sendMessage POST request success, status : {}",
      res->status);
  INF("ChatGPTProvider sendMessage POST request success, body : {}", res->body);
  // 检测响应是否成功
  if (res->status != 200) {
    return "";
  }

  // 解析响应体
  Json::CharReaderBuilder reader;
  std::istringstream responseStream(res->body);
  Json::Value responseBody;
  std::string errs;

  if (Json::parseFromStream(reader, responseStream, &responseBody, &errs)) {

    if (responseBody.isMember("output") && responseBody["output"].isArray() &&
        !responseBody["output"].empty()) {

      auto output = responseBody["output"][0];
      if (output.isMember("content") && output["content"].isArray() &&
          !output["content"].empty() && output["content"][0].isMember("text")) {
        std::string replyString = output["content"][0]["text"].asString();
        INF("ChatGPTProvider sendMessage replyString: {}", replyString);
        return replyString;
      }
    }
  }
  ERR("ChatGPTProvider sendMessage parse response body failed, errs : {}",
      errs);
  return "";
}
// 发送消息 - 增量返回 - 流式响应
std::string ChatGPTProvider::sendMessageStream(
    const std::vector<Message> &messages,
    const std::map<std::string, std::string> &requestParam,
    std::function<void(const std::string &, bool, bool)> callback) {
  // 1. 检测模型是否可用
  if (!isAvailable()) {
    ERR("ChatGPTProvider sendMessage model not available");
    return "";
  }
  // 2. 构造请求
  double temperature = 0.7;
  int max_output_tokens = 2048;
  if (requestParam.find("temperature") != requestParam.end()) {
    temperature = parseDouble(requestParam.at("temperature"));
  }
  if (requestParam.find("maxTokens") != requestParam.end()) {
    max_output_tokens = parseInt(requestParam.at("maxTokens"));
  }

  // 创建历史消息
  Json::Value messageArray(Json::arrayValue);
  for (auto &msg : messages) {
    Json::Value message(Json::objectValue);
    message["role"] = msg._role;
    message["content"] = msg._content;
    messageArray.append(message);
  }

  // 构建请求体
  Json::Value requestBody;
  requestBody["model"] = getModelName();
  requestBody["input"] = messageArray;
  requestBody["temperature"] = temperature;
  requestBody["max_output_tokens"] = max_output_tokens;
  requestBody["stream"] = true;
  // 推理等级：请求未指定推理强度时保持 none（不推理）
  auto itReasoning = requestParam.find("reasoning_effort");
  std::string reasoningEffort =
      (itReasoning != requestParam.end() && !itReasoning->second.empty())
          ? itReasoning->second
          : "";
  Json::Value reasoning;
  reasoning["effort"] = reasoningEffort.empty() ? "none" : reasoningEffort;
  requestBody["reasoning"] = reasoning;

  // 序列化
  Json::StreamWriterBuilder builder;
  builder["indentation"] = "";
  std::string requestBodyStr = Json::writeString(builder, requestBody);

  // 构建请求头
  httplib::Headers headers = {{"Authorization", "Bearer " + _apiKey},
                              {"Content-Type", "application/json"},
                              {"Accept", "text/event-stream"}};
  // 构建请求对象
  httplib::Request req;
  req.method = "POST";
  req.path = "/v1/responses";
  req.body = requestBodyStr;
  req.headers = headers;

  // 流式处理相关变量
  std::string buffer;
  bool isError = false;
  std::string errmsg;
  bool streamFinish = false;
  std::string fullResponse;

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
    INF("ChatGPTProvider sendMessageStream buffer: {}", buffer);

    // 解析每个完整数据块
    size_t pos = 0;
    while ((pos = buffer.find("\n\n")) != std::string::npos) {
      std::string event = buffer.substr(0, pos);
      buffer.erase(0, pos + 2); // 移除已处理的数据块

      // 解析事件类型和具体数据
      std::istringstream eventStream(event);
      std::string eventType;
      std::string eventData;
      std::string line;
      while (std::getline(eventStream, line, '\n')) {
        if (line.empty())
          continue;

        if (line.compare(0, 6, "data: ") == 0) {
          eventData = line.substr(6);
        } else if (line.compare(0, 7, "event: ") == 0) {
          eventType = line.substr(7);
        }
      }
      INF("ChatGPTProvider sendMessageStream eventType: {}, eventData: {}",
          eventType, eventData);
      // 对返回结果序列化
      Json::CharReaderBuilder readerBuilder;
      std::istringstream eventDataStream(eventData);
      Json::Value chunk;
      std::string errs;
      if (!Json::parseFromStream(readerBuilder, eventDataStream, &chunk,
                                 &errs)) {
        ERR("ChatGPTProvider sendMessageStream parse event data failed, errs "
            ": {}",
            errs);
        continue;
      }

      if (eventType == "response.reasoning_summary_text.delta" ||
          eventType == "response.reasoning_text.delta") {
        // 思考链片段（推理摘要/思考原文）：单独回调，不计入正文
        if (chunk.isMember("delta") && chunk["delta"].isString()) {
          std::string reasoning = chunk["delta"].asString();
          if (!reasoning.empty()) {
            callback(reasoning, true, false);
          }
        }
      } else if (eventType == "response.output_text.delta") {
        if (chunk.isMember("delta") && chunk["delta"].isString()) {
          auto delta = chunk["delta"].asString();
          if (delta.empty()) {
            continue;
          }
          callback(delta, false, false);
        } else {
          ERR("ChatGPTProvider sendMessageStream delta chunk not contain "
              "delta field");
          continue;
        }
      } else if (eventType == "response.output_item.done") {
        // 表示一个output_item传输完成，追加到fullResponse中
        if (chunk.isMember("item") && chunk["item"].isObject()) {
          Json::Value item = chunk["item"];
          if (item.isMember("content") && item["content"].isArray() &&
              !item["content"].empty() && item["content"][0].isMember("text") &&
              item["content"][0]["text"].isString()) {
            fullResponse += item["content"][0]["text"].asString();
          }
        }

      } else if (eventType == "response.completed") {
        streamFinish = true;
        callback("", false, true);
        return true;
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
    WRN("stream ended without response.completed");
    callback("", false, true);
  }

  return fullResponse;
}

} // namespace ai_chat_sdk
