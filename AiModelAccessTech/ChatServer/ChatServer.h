#pragma once
#include <ai_chat_sdk/ChatSDK.h>
#include <httplib.h>
#include <iostream>
#include <memory>

namespace ai_chat_server {

// 服务器配置信息
struct ServerConfig {
  std::string host = "0.0.0.0";  // 服务器绑定ip
  int port = 8080;               // 服务器绑定端口
  std::string logLevel = "INFO"; // 日志级别

  // 模型需要的配置信息
  double temperature = 0.7; // 温度参数
  int maxTokens = 1024;     // 最大token数
  // AI推理强度（low/medium/high）,为空表示使用模型默认
  std::string reasoningEffort;
  // HTTP代理地址（host:port 格式）,为空表示不走代理
  std::string proxy;

  // API Key
  std::string deepseekAPIKey; // deepseek API Key
  std::string geminiAPIKey;   // gemini API Key
  std::string chatGPTAPIKey;  // chatGPT API Key

  // Ollama
  std::string ollamaModelName; // Ollama模型名称
  std::string ollamaModelDesc; // Ollama模型描述
  std::string ollamaEndpoint;  // Ollama API 地址
};

class ChatServer {
public:
  ChatServer(const ServerConfig &config);
  bool Start();
  void Stop();
  bool IsRunning() const;

private:
  // 构建响应
  std::string buildResponse(const std::string &errorMessage, bool success);
  // 处理创建会话请求
  void handleCreateSessionRequest(const httplib::Request &req,
                                  httplib::Response &resp);
  // 处理获取会话列表请求
  void handleGetSessionListsRequest(const httplib::Request &req,
                                    httplib::Response &resp);
  // 处理获取模型列表请求
  void handleGetModelListsRequest(const httplib::Request &req,
                                  httplib::Response &resp);
  // 处理删除会话请求
  void handleDeleteSessionRequest(const httplib::Request &req,
                                  httplib::Response &resp);
  // 处理获取历史消息请求
  void handleGetHistoryMessagesRequest(const httplib::Request &req,
                                       httplib::Response &resp);
  // 处理发送消息 - 全量返回请求
  void handleSendMessageRequest(const httplib::Request &req,
                                httplib::Response &resp);
  // 处理发送消息 - 流式返回请求
  void handleSendMessageStreamRequest(const httplib::Request &req,
                                      httplib::Response &resp);
  // 设置HTTP路由规则
  void SetHttpRoutes();

private:
  ServerConfig _config;
  std::unique_ptr<httplib::Server> _chatServer = nullptr;
  std::shared_ptr<ai_chat_sdk::ChatSDK> _sdk = nullptr;
  std::atomic<bool> _isRunning = false;
};

} // namespace ai_chat_server
