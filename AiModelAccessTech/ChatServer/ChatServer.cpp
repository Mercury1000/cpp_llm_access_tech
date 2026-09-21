#include "ChatServer.h"
#include <jsoncpp/json/forwards.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/value.h>
#include <jsoncpp/json/writer.h>
#include <thread>

namespace ai_chat_server {

ChatServer::ChatServer(const ServerConfig &config) : _config(config) {
  _sdk = std::make_shared<ai_chat_sdk::ChatSDK>();
  if (!_sdk) {
    ERR("ChatSDK construction failed");
    abort();
  }
  // 只收集实际配置完整的模型:云端模型有APIKey才加入,Ollama三项齐全才加入
  std::vector<std::shared_ptr<ai_chat_sdk::Config>> modelConfigs;
  auto deepseekConfig = std::make_shared<ai_chat_sdk::APIConfig>();
  deepseekConfig->_modelName = "deepseek-chat"; // ChatSDK按模型名分发,必须设置
  deepseekConfig->_apiKey = config.deepseekAPIKey;
  deepseekConfig->_temperature = config.temperature;
  deepseekConfig->_maxTokens = config.maxTokens;
  deepseekConfig->_proxy = config.proxy;
  if(!deepseekConfig->_apiKey.empty()){
    modelConfigs.push_back(deepseekConfig);
  }

  auto geminiConfig = std::make_shared<ai_chat_sdk::APIConfig>();
  geminiConfig->_modelName = "gemini-3.6-flash";
  geminiConfig->_apiKey = config.geminiAPIKey;
  geminiConfig->_temperature = config.temperature;
  geminiConfig->_maxTokens = config.maxTokens;
  geminiConfig->_proxy = config.proxy;
  if(!geminiConfig->_apiKey.empty()){
    modelConfigs.push_back(geminiConfig);
  }

  auto chatGPTConfig = std::make_shared<ai_chat_sdk::APIConfig>();
  chatGPTConfig->_modelName = "gpt-5.5";
  chatGPTConfig->_apiKey = config.chatGPTAPIKey;
  chatGPTConfig->_temperature = config.temperature;
  chatGPTConfig->_maxTokens = config.maxTokens;
  chatGPTConfig->_proxy = config.proxy;
  if(!chatGPTConfig->_apiKey.empty()){
    modelConfigs.push_back(chatGPTConfig);
  }

  auto ollamaConfig = std::make_shared<ai_chat_sdk::OllamaConfig>();
  ollamaConfig->_modelName = config.ollamaModelName;
  ollamaConfig->_modelDesc = config.ollamaModelDesc;
  ollamaConfig->_endpoint = config.ollamaEndpoint;
  if(!ollamaConfig->_endpoint.empty()&&!ollamaConfig->_modelName.empty()&&!ollamaConfig->_modelDesc.empty()){
    modelConfigs.push_back(ollamaConfig);
  }

  INF("start init ChatSDK models...");
  if(modelConfigs.empty()){
    ERR("ChatServer config error, no model config is set");
    abort();
  }
  if (!_sdk->initModels(
    modelConfigs)) {
    ERR("ChatSDK init Failed!!!");
    abort();
  }
  INF("ChatSDK models init success");

  _chatServer = std::make_unique<httplib::Server>();
  if (!_chatServer) {
    ERR("ChatServer init Failed!!!");
    abort();
  }
  INF("ChatServer init success!!!");
}

bool ChatServer::Start() {

  if (_isRunning.load()) {
    ERR("ChatServer is already running");
    return false;
  }
  // 设置HTTP路由规则
  SetHttpRoutes();

  // 设置静态资源路径
  // 前端所有资源都存放在www目录下
  // httplib默认首页为index.html,访问 http://host:port 默认访问到index.html文件
  _chatServer->set_mount_point("/", "./www");

  // 先标记为运行中,再启动监听线程;监听若立即失败(如端口被占用),由线程复位
  _isRunning.store(true);

  std::thread ServerThread([this] {
    // listen 是阻塞调用：正常情况只有 Stop() 后才会返回；
    // 若立即返回 false，说明启动失败（如端口被占用），需要复位状态
    bool ok = _chatServer->listen(_config.host.c_str(), _config.port);
    if (!ok) {
      ERR("ChatServer listen failed on {}:{}", _config.host, _config.port);
      _isRunning.store(false); // 监听失败复位，允许重新 Start()
    }
  });
  ServerThread.detach();
  INF("ChatServer start success!!!");
  return true;
}

void ChatServer::Stop() {
  if (!_isRunning.load()) {
    ERR("ChatServer is not running");
    return;
  }

  if (_chatServer) {
    _chatServer->stop();
  }

  _isRunning.store(false);
  INF("ChatServer stopped successfully");
}
bool ChatServer::IsRunning() const { return _isRunning.load(); }

// 构建响应
std::string ChatServer::buildResponse(const std::string &errorMessage,
                                      bool success) {
  Json::Value errorJson;
  errorJson["message"] = errorMessage;
  errorJson["success"] = success;
  Json::StreamWriterBuilder builder;
  return Json::writeString(builder, errorJson);
}
// 处理创建会话请求
void ChatServer::handleCreateSessionRequest(const httplib::Request &req,
                                            httplib::Response &resp) {

  Json::Value requestJson;
  Json::Reader reader;
  if (!reader.parse(req.body, requestJson)) {
    std::string errorJsonStr = buildResponse("Invalid request body", false);
    resp.status = 500;
    resp.set_content(errorJsonStr, "application/json");
    return;
  }

  // 获取模型名称
  std::string modelName = requestJson.get("model", "deepseek-chat").asString();

  // 校验模型是否已配置且可用(防止默认模型未配置时建会话成功、发消息才失败)
  bool modelAvailable = false;
  for (const auto &m : _sdk->getAvailableModels()) {
    if (m._modelName == modelName) {
      modelAvailable = true;
      break;
    }
  }
  if (!modelAvailable) {
    std::string errorJsonStr =
        buildResponse("model not available: " + modelName, false);
    resp.status = 400; // 模型不可用
    resp.set_content(errorJsonStr, "application/json");
    return;
  }

  // 创建会话
  auto sessionId = _sdk->createSession(modelName);
  if (sessionId.empty()) {
    std::string errorJsonStr = buildResponse("Create session failed", false);
    resp.status = 500;
    resp.set_content(errorJsonStr, "application/json");
    return;
  }
  // 构建响应
  Json::Value dataJson;
  dataJson["session_id"] = sessionId;
  dataJson["model"] = modelName;

  Json::Value responseJson;
  responseJson["data"] = dataJson;
  responseJson["success"] = true;
  responseJson["message"] = "Create session success";

  Json::StreamWriterBuilder builder;
  std::string successJsonStr = Json::writeString(builder, responseJson);

  resp.status = 200;
  resp.set_content(successJsonStr, "application/json");
}

// 处理获取会话列表请求
void ChatServer::handleGetSessionListsRequest(const httplib::Request &req,
                                              httplib::Response &resp) {
  Json::Value dataArray(Json::arrayValue);
  auto sessionIds = _sdk->getSessionList();
  for (auto &sessionId : sessionIds) {
    auto session = _sdk->getSession(sessionId);
    Json::Value sessionJson;
    sessionJson["id"] = sessionId;
    sessionJson["model"] = session->_modelName;
    sessionJson["created_at"] = session->_createdAt;
    sessionJson["updated_at"] = session->_updatedAt;
    sessionJson["message_count"] = session->_messages.size();
    if (!session->_messages.empty()) {
      sessionJson["first_user_message"] = session->_messages.front()._content;
    }
    dataArray.append(sessionJson);
  }

  Json::Value responseJson;
  responseJson["success"] = true;
  responseJson["message"] = "Get session lists success";
  responseJson["data"] = dataArray;

  Json::StreamWriterBuilder builder;
  std::string successJsonStr = Json::writeString(builder, responseJson);

  resp.status = 200;
  resp.set_content(successJsonStr, "application/json");
}
// 处理获取模型列表请求
void ChatServer::handleGetModelListsRequest(const httplib::Request &req,
                                            httplib::Response &resp) {
  Json::Value dataArray(Json::arrayValue);
  auto modelInfos = _sdk->getAvailableModels();
  for (auto &modelInfo : modelInfos) {
    Json::Value modelJson;
    modelJson["name"] = modelInfo._modelName;
    modelJson["desc"] = modelInfo._modelDesc;
    dataArray.append(modelJson);
  }
  Json::Value responseJson;
  responseJson["success"] = true;
  responseJson["message"] = "Get model lists success";
  responseJson["data"] = dataArray;

  Json::StreamWriterBuilder builder;
  std::string successJsonStr = Json::writeString(builder, responseJson);

  resp.status = 200;
  resp.set_content(successJsonStr, "application/json");
}

// 处理删除会话请求
void ChatServer::handleDeleteSessionRequest(const httplib::Request &req,
                                            httplib::Response &resp) {

  // 处理删除会话请求
  // httplib(0.18.x)路径参数使用 :param 语法,参数存放在 req.path_params 中
  std::string sessionId = req.path_params.at("session_id");

  // 删除会话
  if (!_sdk->deleteSession(sessionId)) {
    std::string errorJsonStr = buildResponse("session not found", false);
    resp.status = 404; // 会话不存在
    resp.set_content(errorJsonStr, "application/json");
    return;
  } else {
    std::string successJsonStr = buildResponse("Delete session success", true);
    resp.status = 200;
    resp.set_content(successJsonStr, "application/json");
    return;
  }
}
// 处理获取历史消息请求
void ChatServer::handleGetHistoryMessagesRequest(const httplib::Request &req,
                                                 httplib::Response &resp) {
  std::string sessionId = req.path_params.at("session_id");
  auto session = _sdk->getSession(sessionId);
  if (session == nullptr) {
    std::string errorJsonStr = buildResponse("session not found", false);
    resp.status = 404; // 会话不存在
    resp.set_content(errorJsonStr, "application/json");
    return;
  }
  Json::Value dataArray(Json::arrayValue);
  for (auto &message : session->_messages) {
    Json::Value messageJson;
    messageJson["id"] = message._messageId;
    messageJson["role"] = message._role;
    messageJson["content"] = message._content;
    messageJson["timestamp"] = message._timestamp;
    dataArray.append(messageJson);
  }

  Json::Value responseJson;
  responseJson["success"] = true;
  responseJson["message"] = "Get history messages success";
  responseJson["data"] = dataArray;

  Json::StreamWriterBuilder builder;
  std::string successJsonStr = Json::writeString(builder, responseJson);

  resp.status = 200;
  resp.set_content(successJsonStr, "application/json");
}
// 处理发送消息 - 全量返回请求
void ChatServer::handleSendMessageRequest(const httplib::Request &req,
                                          httplib::Response &resp) {
  Json::Value requestJson;
  Json::Reader reader;
  if (!reader.parse(req.body, requestJson)) {
    std::string errorJsonStr = buildResponse("invalid request body", false);
    resp.status = 500; // 无效请求体
    resp.set_content(errorJsonStr, "application/json");
    return;
  }

  std::string sessionId = requestJson["session_id"].asString();
  std::string message = requestJson["message"].asString();
  std::string reasoningEffort = requestJson["reasoning_effort"].asString();
  
  if (sessionId.empty() || message.empty()) {
    std::string errorJsonStr =
        buildResponse("session_id or message is empty", false);
    resp.status = 500; // 无效请求体
    resp.set_content(errorJsonStr, "application/json");
    return;
  }

  // 推理等级安全校验:仅允许 low/medium/high,为空表示使用模型默认
  if (!reasoningEffort.empty() && reasoningEffort != "low" &&
      reasoningEffort != "medium" && reasoningEffort != "high") {
    std::string errorJsonStr =
        buildResponse("invalid reasoning_effort, allowed: low/medium/high",
                      false);
    resp.status = 400; // 参数不合法
    resp.set_content(errorJsonStr, "application/json");
    return;
  }

  auto assistantMessage = _sdk->sendMessage(sessionId, message, reasoningEffort);
  if (assistantMessage.empty()) {
    std::string errorJsonStr = buildResponse("send message failed", false);
    resp.status = 500; // 无效请求体
    resp.set_content(errorJsonStr, "application/json");
    return;
  }

  Json::Value dataJson;
  dataJson["session_id"] = sessionId;
  dataJson["response"] = assistantMessage;

  Json::Value responseJson;
  responseJson["success"] = true;
  responseJson["message"] = "Send message success";
  responseJson["data"] = dataJson;

  Json::StreamWriterBuilder builder;
  std::string successJsonStr = Json::writeString(builder, responseJson);

  resp.status = 200;
  resp.set_content(successJsonStr, "application/json");
}
// 处理发送消息 - 流式返回请求
void ChatServer::handleSendMessageStreamRequest(const httplib::Request &req,
                                                httplib::Response &resp) {
  Json::Value requestJson;
  Json::Reader reader;
  if (!reader.parse(req.body, requestJson)) {
    std::string errorJsonStr = buildResponse("invalid request body", false);
    resp.status = 500; // 无效请求体
    resp.set_content(errorJsonStr, "application/json");
    return;
  }

  std::string sessionId = requestJson["session_id"].asString();
  std::string message = requestJson["message"].asString();
  std::string reasoningEffort = requestJson["reasoning_effort"].asString();
  
  if (sessionId.empty() || message.empty()) {
    std::string errorJsonStr =
        buildResponse("session_id or message is empty", false);
    resp.status = 500; // 无效请求体
    resp.set_content(errorJsonStr, "application/json");
    return;
  }

  // 推理等级安全校验:仅允许 low/medium/high,为空表示使用模型默认
  if (!reasoningEffort.empty() && reasoningEffort != "low" &&
      reasoningEffort != "medium" && reasoningEffort != "high") {
    std::string errorJsonStr =
        buildResponse("invalid reasoning_effort, allowed: low/medium/high",
                      false);
    resp.status = 400; // 参数不合法
    resp.set_content(errorJsonStr, "application/json");
    return;
  }

  // 准备流式响应
  resp.status = 200;
  resp.set_header("Cache-Control",
                  "no-cache"); // 禁用缓存 ,服务器立即发送数据到网络
  resp.set_header("Connection", "keep-alive"); // 保持连接,服务器不关闭连接
  resp.set_header("Access-Control-Allow-Origin", "*");  // 允许跨域请求
  resp.set_header("Access-Control-Allow-Headers", "*"); // 允许所有请求头
  // set_chunked_content_provider:告诉客户端，响应不是一次性发送的，而是分多次发送的，一般用在实时响应场景或者流式数据传输场景
  resp.set_chunked_content_provider(
      "text/event-stream",
      [this, sessionId, message, reasoningEffort](size_t offset,
                                                  httplib::DataSink &sink) -> bool {
                                    // 标记是否收到过"流结束"回调，用于区分"正常空回复"和"发送失败"
                                    bool streamFinished = false;
        auto writeChunk = [&](const std::string &chunk, bool isReasoning,
                              bool last) -> bool {
          // 空内容不产生 data 行（Provider 层已过滤空片段，这里兜底）
          if (!chunk.empty()) {
            // valueToQuotedString 对 chunk 做 JSON 转义，防止换行/引号破坏 SSE 格式；
            // 中文会转成 \uXXXX，前端 JSON.parse 时自动还原
            std::string quoted = Json::valueToQuotedString(chunk.c_str());
            // 思考链用 SSE 命名事件 reasoning 下发，正文走默认 message 事件
            std::string SSEstring =
                isReasoning ? ("event: reasoning\ndata: " + quoted + "\n\n")
                            : ("data: " + quoted + "\n\n");
            // 将模型返回的chunk写入响应流,立即发送SSE数据到客户端
            sink.write(SSEstring.c_str(), SSEstring.size());
          }
          if (last) {
            streamFinished = true; // 收到结束回调
            std::string doneData = "data: [DONE]\n\n";
            sink.write(doneData.c_str(), doneData.size());
            sink.done(); // 表示流式响应结束
            return false;
          }
          return true;
        };

        // 先发一条 SSE 注释行作为连接保活，避免客户端长时间等待；
        // 注释行不以 data: 开头，前端按 data 事件解析时会自动忽略
        std::string ping = ": connected\n\n";
        sink.write(ping.c_str(), ping.size());
        // 正常结束会回调 ("" , true)；若返回空串且没有结束回调，
        // 说明发送失败（模型不可用/会话无效等），必须主动兜底结束流，
        // 否则客户端会一直等待 [DONE]
        std::string fullResponse =
            _sdk->sendMessageStream(sessionId, message, writeChunk, reasoningEffort);
        if (fullResponse.empty() && !streamFinished) {
          std::string errorEvent =
              "data: {\"error\":\"send message failed\"}\n\n";
          sink.write(errorEvent.c_str(), errorEvent.size());
          std::string doneData = "data: [DONE]\n\n";
          sink.write(doneData.c_str(), doneData.size());
          sink.done();
        }
        return false; // 不再有后续数据
      });
}

void ChatServer::SetHttpRoutes() {
  _chatServer->Post("/api/session", [this](const httplib::Request &req,
                                           httplib::Response &resp) {
    handleCreateSessionRequest(req, resp);
  });
  _chatServer->Get("/api/sessions", [this](const httplib::Request &req,
                                           httplib::Response &resp) {
    handleGetSessionListsRequest(req, resp);
  });
  _chatServer->Get("/api/models", [this](const httplib::Request &req,
                                         httplib::Response &resp) {
    handleGetModelListsRequest(req, resp);
  });

  _chatServer->Delete(
      "/api/session/:session_id",
      [this](const httplib::Request &req, httplib::Response &resp) {
        handleDeleteSessionRequest(req, resp);
      });
  _chatServer->Get(
      "/api/session/:session_id/history",
      [this](const httplib::Request &req, httplib::Response &resp) {
        handleGetHistoryMessagesRequest(req, resp);
      });
  _chatServer->Post("/api/message", [this](const httplib::Request &req,
                                           httplib::Response &resp) {
    handleSendMessageRequest(req, resp);
  });
  // 处理发送消息 - 流式返回请求
  _chatServer->Post("/api/message/async", [this](const httplib::Request &req,
                                                 httplib::Response &resp) {
    handleSendMessageStreamRequest(req, resp);
  });
}

} // namespace ai_chat_server
