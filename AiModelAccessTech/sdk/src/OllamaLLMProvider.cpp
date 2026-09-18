#include "../include/OllamaLLMProvider.h"
#include <httplib.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/writer.h>

namespace ai_chat_sdk {
bool OllamaLLMProvider::initModel(
    const std::map<std::string, std::string> &modelConfig) {
  // 初始化模型名称
  if (modelConfig.find("model_name") == modelConfig.end()) {
    ERR("OllamaLLMProvider::initModel: model_name is not found in modelConfig");
    return false;
  }
  _modelName = modelConfig.at("model_name");

  // 初始化模型描述
  if (modelConfig.find("model_desc") == modelConfig.end()) {
    ERR("OllamaLLMProvider::initModel: model_desc is not found in modelConfig");
    return false;
  }
  _modelDesc = modelConfig.at("model_desc");

  // 初始化endpoint
  if (modelConfig.find("endpoint") == modelConfig.end()) {
    ERR("OllamaLLMProvider::initModel: endpoint is not found in modelConfig");
    return false;
  }
  _endpoint = modelConfig.at("endpoint");

  // 初始化模型是否有效
  _isAvailable = true;
  return true;
}
// 检测模型是否有效
bool OllamaLLMProvider::isAvailable() const { return _isAvailable; }
// 获取模型名称
std::string OllamaLLMProvider::getModelName() const { return _modelName; }
// 获取模型描述
std::string OllamaLLMProvider::getModelDesc() const { return _modelDesc; }
// 发送消息 - 全量返回
std::string OllamaLLMProvider::sendMessage(
    const std::vector<Message> &messages,
    const std::map<std::string, std::string> &requestParam) {

  // 1. 检测模型是否可用
  if (!isAvailable()) {
    ERR("OllamaLLMProvider::sendMessage: model not available");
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
  // 3. 构造历史消息
  Json::Value messageArray(Json::arrayValue);
  for (auto &msg : messages) {
    Json::Value message(Json::objectValue);
    message["role"] = msg._role;
    message["content"] = msg._content;
    messageArray.append(message);
  }
  // 4. 构造请求体
  Json::Value requestBody(Json::objectValue);
  requestBody["model"] = _modelName;
  requestBody["messages"] = messageArray;
  requestBody["temperature"] = temperature;
  requestBody["num_ctx"] = maxTokens;
  requestBody["stream"] = false;

  Json::StreamWriterBuilder builder;
  std::string requestBodyStr = Json::writeString(builder, requestBody);

  // 创建http客户端
  httplib::Client client(_endpoint.c_str());
  client.set_connection_timeout(30, 0); // 连接超时时间为30秒
  client.set_read_timeout(60, 0);       // 读取超时时间为60秒

  // 设置请求头
  httplib::Headers headers = {{"Content-Type", "application/json"}};

  // 发送Post请求
  auto response =
      client.Post("/api/chat", headers, requestBodyStr, "application/json");
  if (!response) {
    ERR("OllamaLLMProvider::sendMessage failed to send request ,error: {}",
        httplib::to_string(response.error()));
    return "";
  }
  INF("OllamaLLMProvider sendMessage POST request success, status : {}",
      response->status);
  INF("OllamaLLMProvider sendMessage POST request success, body : {}",
      response->body);
  // 检测响应是否成功
  if (response->status != 200) {
    return "";
  }
  // 反序列化
  Json::CharReaderBuilder readerBuilder;
  Json::Value responseBody;
  std::string parseError;
  std::istringstream responseStream(response->body);
  if (!Json::parseFromStream(readerBuilder, responseStream, &responseBody,
                             &parseError)) {
    ERR("OllamaLLMProvider sendMessage parse failed, error: {}", parseError);
    return "";
  }

  if (responseBody.isMember("message") && responseBody["message"].isObject() &&
      responseBody["message"].isMember("content")) {
    std::string content = responseBody["message"]["content"].asString();
    INF("OllamaLLMProvider sendMessage : content : {}", content);
    return content;
  }

  // 处理其他情况
  ERR("OllamaLLMProvider sendMessage : invalid format");
  return "";
}
// 发送消息 - 增量返回 - 流式响应
std::string OllamaLLMProvider::sendMessageStream(
    const std::vector<Message> &messages,
    const std::map<std::string, std::string> &requestParam,
    std::function<void(const std::string &, bool)> callback) {
  // 1. 检测模型是否可用
  if (!isAvailable()) {
    ERR("OllamaLLMProvider::sendMessage: model not available");
    return "";
  }
  // 2. 构造请求参数
  double temperature = 0.7;
  int maxTokens = 2048;
  if (requestParam.find("temperature") != requestParam.end()) {
    temperature = std::stod(requestParam.at("temperature"));
  }
  if (requestParam.find("maxTokens") != requestParam.end()) {
    maxTokens = std::stoi(requestParam.at("maxTokens"));
  }
  // 3. 构造历史消息
  Json::Value messageArray(Json::arrayValue);
  for (auto &msg : messages) {
    Json::Value message(Json::objectValue);
    message["role"] = msg._role;
    message["content"] = msg._content;
    messageArray.append(message);
  }
  // 4. 构造请求体
  Json::Value requestBody(Json::objectValue);
  requestBody["model"] = _modelName;
  requestBody["messages"] = messageArray;
  requestBody["temperature"] = temperature;
  requestBody["num_ctx"] = maxTokens;
  requestBody["stream"] = true;

  Json::StreamWriterBuilder builder;
  std::string requestBodyStr = Json::writeString(builder, requestBody);

  // 设置请求头
  httplib::Headers headers = {{"Content-Type", "application/json"},
                              {"Accept", "text/event-stream"}};

  // 构建请求对象
  httplib::Request request;
  request.method = "POST";
  request.path = "/api/chat";
  request.body = requestBodyStr;
  request.headers = headers;

  // 流式处理变量
  std::string buffer;        // 接受流式响应的数据块
  bool gotError = false;     // 标记响应是否成功
  std::string errorMsg;      // 错误描述符
  int statusCode = 0;        // 响应状态码
  bool streamFinish = false; // 标记流式响应是否完成
  std::string fullResponse;  // 累积完整的响应

  // 设置响应处理器
  request.response_handler = [&](const httplib::Response &res) {
    if (res.status != 200) {
      gotError = true;
      errorMsg = "HTTP status code: " + std::to_string(res.status);
      return false; // 终止请求
    }
    return true; // 继续接收后续数据
  };

  // 设置数据接收处理器
  request.content_receiver = [&](const char *data, size_t len, size_t offset,
                                 size_t totalLength) {
    // 验证响应头是否错误，如果出错就不需要再继续接收数据
    if (gotError) {
      return false;
    }
    // 追加数据到缓冲区
    buffer.append(data, len);

    // 处理每个数据块，数据块之间是以\n间隔的
    // 注意：此处接收到的数据块并不是模型返回的SSE格式的数据，而是经过Ollama服务器处理之后的数据
    size_t pos = 0;
    while ((pos = buffer.find("\n")) != std::string::npos) {
      std::string chunk = buffer.substr(0, pos);
      buffer.erase(0, pos + 1);
      callback(chunk, false);

      if (chunk.empty()) {
        continue;
      }

      // 反序列化
      Json::CharReaderBuilder readerBuilder;
      Json::Value chunkJson;
      std::string parseError;
      std::istringstream responseStream(chunk);
      if (!Json::parseFromStream(readerBuilder, responseStream, &chunkJson,
                                 &parseError)) {
        WRN("OllamaLLMProvider sendMessageStream parse failed, error: {}",
            parseError);
        continue;
      }

      // 处理结束标记
      if (chunkJson.get("done", true).asBool()) {
        streamFinish = true;
        callback("", true);
        break;
      }
      // 提取数据
      if (chunkJson.isMember("message") && chunkJson["message"].isObject() &&
          chunkJson["message"].isMember("content")) {
        std::string content = chunkJson["message"]["content"].asString();
        fullResponse += content;
        INF("OllamaLLMProvider sendMessageStream : content : {}", content);
        callback(content, false);
      }
    }

    return true;
  };

  // 创建http客户端
  httplib::Client client(_endpoint.c_str());
  client.set_connection_timeout(30, 0); // 连接超时时间为30秒
  client.set_read_timeout(300, 0);      // 读取超时时间为300秒

  // 发送请求
  auto res = client.send(request);
  if (!res) {
    ERR("OllamaLLMProvider sendMessageStream send failed, error: {}",
        httplib::to_string(res.error()));
    return "";
  }

  if (!streamFinish) {
    WRN("stream ended without [DONE] marker");
    callback("", true);
  }

  return fullResponse;
}

} // namespace ai_chat_sdk