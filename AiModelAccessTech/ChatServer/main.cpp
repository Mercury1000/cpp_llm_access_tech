#include "ChatServer.h"
#include "util/log.h"

#include <gflags/gflags.h>

#include <atomic>
#include <cctype>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include <unistd.h>

// =====================================================================
// 版本号(默认从 1.0.0 开始)
// =====================================================================
constexpr const char *kVersion = "1.0.0";

// =====================================================================
// 使用 gflags 定义 ServerConfig 所需的配置参数
//   - 服务器绑定地址/端口、日志级别、温度、最大 token、Ollama 配置
//   均可通过命令行或配置文件(通过 --flagfile=ChatServer.conf)获取
//   - 云端大模型 API Key 从环境变量获取,不使用命令行参数
// =====================================================================
DEFINE_string(host, "0.0.0.0", "服务器绑定的地址");
DEFINE_int32(port, 8080, "服务器绑定的端口");
DEFINE_string(log_level, "info", "日志级别: debug/info/warn/error/off");

DEFINE_double(temperature, 0.7, "模型温度参数,取值范围[0.0, 2.0]");
DEFINE_int32(max_tokens, 2048, "模型单次生成的最大 token 数");

DEFINE_string(ollama_model_name, "", "Ollama 本地模型名称,不能为空");
DEFINE_string(ollama_model_desc, "", "Ollama 本地模型描述,不能为空");
DEFINE_string(ollama_endpoint, "", "Ollama API 地址,不能为空");

// =====================================================================
// 环境变量名称(云端大模型 API Key)
// =====================================================================
constexpr const char *kEnvDeepSeekAPIKey = "DEEPSEEK_API_KEY";
constexpr const char *kEnvChatGPTAPIKey = "CHATGPT_API_KEY";
constexpr const char *kEnvGeminiAPIKey = "GEMINI_API_KEY";

namespace {

// 进程运行标记,用于接收 Ctrl+C / kill 信号后优雅退出
std::atomic<bool> g_running{true};

void signalHandler(int) { g_running.store(false); }

// 从环境变量读取字符串,不存在时返回空串
std::string getEnv(const char *name) {
  const char *value = std::getenv(name);
  return value == nullptr ? std::string() : std::string(value);
}

std::string toLower(std::string s) {
  for (auto &c : s) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return s;
}

std::string toUpper(std::string s) {
  for (auto &c : s) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  return s;
}

// 将日志级别字符串转换为 mylog 使用的整数级别(见 util/log.h)
int logLevelToInt(const std::string &level) {
  const std::string l = toLower(level);
  if (l == "debug") return 1;
  if (l == "info") return 2;
  if (l == "warn" || l == "warning") return 3;
  if (l == "error") return 4;
  if (l == "off") return 6;
  return 2; // 默认 info
}

// 打印版本号
void printVersion() {
  std::cout << "AIChatServer version " << kVersion << std::endl;
}

// 打印使用说明
void printUsage(const char *prog) {
  std::cout
      << "AIChatServer - 多模型对话服务端\n"
      << "版本: " << kVersion << "\n\n"
      << "用法: " << prog << " [选项]\n\n"
      << "参数选项说明:\n"
      << "  --host=<地址>              服务器绑定地址(默认 0.0.0.0)\n"
      << "  --port=<端口>              服务器绑定端口(默认 8080)\n"
      << "  --log_level=<级别>         日志级别: debug/info/warn/error/off(默认 info)\n"
      << "  --temperature=<值>         模型温度,取值范围 0.0~2.0(默认 0.7)\n"
      << "  --max_tokens=<数量>        模型最大生成 token 数(默认 2048)\n"
      << "  --ollama_model_name=<名>   Ollama 模型名称(必填)\n"
      << "  --ollama_model_desc=<描述> Ollama 模型描述(必填)\n"
      << "  --ollama_endpoint=<地址>   Ollama API 地址(必填)\n"
      << "  --flagfile=<文件>          从配置文件加载参数\n"
      << "  -h, --help                 显示本使用说明\n"
      << "  -v, --version              显示版本号\n\n"
      << "云端大模型 API Key 通过环境变量提供(不从命令行获取):\n"
      << "  " << kEnvDeepSeekAPIKey << "   DeepSeek API Key\n"
      << "  " << kEnvChatGPTAPIKey << "   ChatGPT API Key\n"
      << "  " << kEnvGeminiAPIKey << "    Gemini API Key\n\n"
      << "使用案例:\n"
      << "  # 使用默认参数启动\n"
      << "  " << prog << "\n\n"
      << "  # 指定端口与日志级别启动\n"
      << "  " << prog << " --port=9000 --log_level=debug\n\n"
      << "  # 通过配置文件启动(配置位于 ChatServer.conf)\n"
      << "  " << prog << " --flagfile=ChatServer.conf\n\n"
      << "  # 完整命令行示例\n"
      << "  DEEPSEEK_API_KEY=xxx " << prog
      << " --host=0.0.0.0 --port=8080 --temperature=0.7 "
         "--max_tokens=2048 \\\n"
      << "      --ollama_model_name=qwen2.5 --ollama_model_desc=本地模型 "
         "--ollama_endpoint=http://127.0.0.1:11434\n\n"
      << "ChatServer 接口说明:\n"
      << "  POST   /api/session                      创建会话(body: {\"model\": "
         "\"模型名\"})\n"
      << "  GET    /api/sessions                     获取全部会话列表\n"
      << "  GET    /api/models                       获取可用模型列表\n"
      << "  DELETE /api/session/{session_id}         删除指定会话\n"
      << "  GET    /api/session/{session_id}/history 获取指定会话历史消息\n"
      << "  POST   /api/message                      发送消息(全量返回,body: "
         "{\"session_id\", \"message\"})\n"
      << "  POST   /api/message/async                发送消息(SSE 流式返回)\n";
}

// 对配置参数进行安全检查,返回 false 表示校验失败
bool validateConfig(double temperature, int maxTokens,
                    const std::string &deepseekKey,
                    const std::string &chatGPTKey,
                    const std::string &geminiKey,
                    const std::string &ollamaModelName,
                    const std::string &ollamaModelDesc,
                    const std::string &ollamaEndpoint) {
  bool ok = true;

  if (temperature < 0.0 || temperature > 2.0) {
    std::cerr << "配置错误: 温度值必须在 0 到 2 之间,当前值: " << temperature
              << std::endl;
    ok = false;
  }
  if (maxTokens < 0) {
    std::cerr << "配置错误: 最大 token 数不能为负数,当前值: " << maxTokens
              << std::endl;
    ok = false;
  }
  if (deepseekKey.empty() && chatGPTKey.empty() && geminiKey.empty()) {
    std::cerr << "配置错误: deepseek/chatgpt/gemini 的 API Key 至少需要配置一个"
              << std::endl;
    ok = false;
  }
  if (ollamaModelName.empty() || ollamaModelDesc.empty() ||
      ollamaEndpoint.empty()) {
    std::cerr << "配置错误: Ollama 的模型名称、模型描述、API 地址都不能为空"
              << std::endl;
    ok = false;
  }

  return ok;
}

} // namespace

int main(int argc, char **argv) {
  // 先处理帮助/版本参数,提供友好的使用说明
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "-h" || arg == "--help") {
      printUsage(argv[0]);
      return 0;
    }
    if (arg == "-v" || arg == "--version") {
      printVersion();
      return 0;
    }
  }

  // 通过 gflags 解析命令行参数(参数可能来自命令行,也可能来自 flagfile)
  gflags::ParseCommandLineFlags(&argc, &argv, true);

  // 从环境变量读取云端大模型 API Key
  const std::string deepseekKey = getEnv(kEnvDeepSeekAPIKey);
  const std::string chatGPTKey = getEnv(kEnvChatGPTAPIKey);
  const std::string geminiKey = getEnv(kEnvGeminiAPIKey);

  // 配置参数安全检查
  if (!validateConfig(FLAGS_temperature, FLAGS_max_tokens, deepseekKey,
                      chatGPTKey, geminiKey, FLAGS_ollama_model_name,
                      FLAGS_ollama_model_desc, FLAGS_ollama_endpoint)) {
    std::cerr << "请输入 ./AIChatServer -h 或者 ./AIChatServer --help 查看使用说明"
              << std::endl;
    return EXIT_FAILURE;
  }

  // 初始化日志
  mylog::log_settings settings;
  settings.level = logLevelToInt(FLAGS_log_level);
  settings.path = "AIChatServer.log";
  mylog::log_init("AIChatServer", settings);

  // 组装 ServerConfig
  ai_chat_server::ServerConfig config;
  config.host = FLAGS_host;
  config.port = FLAGS_port;
  config.logLevel = toUpper(FLAGS_log_level);
  config.temperature = FLAGS_temperature;
  config.maxTokens = FLAGS_max_tokens;
  config.deepseekAPIKey = deepseekKey;
  config.chatGPTAPIKey = chatGPTKey;
  config.geminiAPIKey = geminiKey;
  config.ollamaModelName = FLAGS_ollama_model_name;
  config.ollamaModelDesc = FLAGS_ollama_model_desc;
  config.ollamaEndpoint = FLAGS_ollama_endpoint;

  // 注册信号处理器,支持 Ctrl+C / kill 优雅退出
  std::signal(SIGINT, signalHandler);
  std::signal(SIGTERM, signalHandler);

  ai_chat_server::ChatServer server(config);

  // 让服务器在单独线程中运行,避免阻塞主线程
  // (ChatServer::Start 内部把阻塞的 listen 放入独立线程并立即返回)
  std::thread serverThread([&server]() {
    if (!server.Start()) {
      std::cerr << "服务器启动失败" << std::endl;
    }
  });

  // 主线程等待退出信号,不承担服务器的阻塞 I/O
  while (g_running.load()) {
    pause();
  }

  server.Stop();
  if (serverThread.joinable()) {
    serverThread.join();
  }
  INF("AIChatServer stopped");
  return 0;
}