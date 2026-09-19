#include "ChatServer.h"
#include <gflags/gflags.h>
#include <atomic>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>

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
DEFINE_string(reasoning_effort, "", "AI推理强度(low/medium/high),为空使用模型默认");
DEFINE_string(proxy, "", "HTTP代理地址(host:port 格式),为空表示不走代理");

DEFINE_string(ollama_model_name, "", "Ollama 本地模型名称,不能为空");
DEFINE_string(ollama_model_desc, "", "Ollama 本地模型描述,不能为空");
DEFINE_string(ollama_endpoint, "", "Ollama API 地址,不能为空");

// =====================================================================
// 环境变量名称(云端大模型 API Key)
// =====================================================================
constexpr const char *kEnvDeepSeekAPIKey = "deepseek_apikey";
constexpr const char *kEnvChatGPTAPIKey = "chatgpt_apikey";
constexpr const char *kEnvGeminiAPIKey = "gemini_apikey";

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
      << "  --reasoning_effort=<级别>  AI推理强度: low/medium/high(默认使用模型默认)\n"
      << "  --proxy=<地址>             HTTP代理,host:port 格式(默认不走代理)\n"
      << "  --ollama_model_name=<名>   Ollama 模型名称(可选,启用本地模型时必填)\n"
      << "  --ollama_model_desc=<描述> Ollama 模型描述(可选,启用本地模型时必填)\n"
      << "  --ollama_endpoint=<地址>   Ollama API 地址(可选,启用本地模型时必填)\n"
      << "  --flagfile=<文件>          从指定配置文件加载参数\n"
      << "  -h, --help                 显示本使用说明\n"
      << "  -v, --version              显示版本号\n\n"
      << "云端大模型 API Key 通过环境变量提供(不从命令行获取):\n"
      << "  " << kEnvDeepSeekAPIKey << "   DeepSeek API Key\n"
      << "  " << kEnvChatGPTAPIKey << "   ChatGPT API Key\n"
      << "  " << kEnvGeminiAPIKey << "    Gemini API Key\n"
      << "启动条件: 至少配置一个云端 API Key,或一组完整的 Ollama 配置(本地模型可选)\n\n"
      << "使用案例:\n"
      << "  # 使用默认参数启动\n"
      << "  " << prog << "\n\n"
      << "  # 指定端口与日志级别启动\n"
      << "  " << prog << " --port=9000 --log_level=debug\n\n"
      << "  # 配置文件启动:无命令行参数时自动加载 ./ChatServer.conf\n"
      << "  " << prog << " --flagfile=ChatServer.conf\n\n"
      << "  # 完整命令行示例(云端模型 + 可选的 Ollama 本地模型)\n"
      << "  deepseek_apikey=xxx " << prog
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
    ERR("配置错误: 温度值必须在 0 到 2 之间,当前值: {}", temperature);
    ok = false;
  }
  if (maxTokens < 0) {
    ERR("配置错误: 最大 token 数不能为负数,当前值: {}", maxTokens);
    ok = false;
  }
  // 云端模型:至少配置一个 API Key 即可用
  bool cloudOK = !deepseekKey.empty() || !chatGPTKey.empty() ||
                 !geminiKey.empty();
  // 本地模型:Ollama 三项(模型名/描述/地址)全部填写才算配置完整
  bool ollamaOK = !ollamaModelName.empty() && !ollamaModelDesc.empty() &&
                  !ollamaEndpoint.empty();

  // 云端 API Key 与 Ollama 至少有一类配置完整,服务器才能运行
  if (!cloudOK && !ollamaOK) {
    ERR("配置错误: 至少需要一个云端模型 API Key,或一组完整的 Ollama 配置"
        "(模型名称/描述/地址)");
    ok = false;
  }

  // Ollama 只填了一部分(1~2项)时不会被加载,给出警告提示(不阻断启动)
  int ollamaFilled = !ollamaModelName.empty() + !ollamaModelDesc.empty() +
                     !ollamaEndpoint.empty();
  if (ollamaFilled > 0 && ollamaFilled < 3) {
    WRN("Ollama 配置不完整(模型名称/描述/地址需同时提供),已忽略本地模型");
  }

  return ok;
}

} // namespace

int main(int argc, char **argv) {
  // 先处理帮助/版本参数,提供友好的使用说明
  if (argc == 2) {
    const std::string arg = argv[1];
    if (arg == "-h" || arg == "--help") {
      printUsage(argv[0]);
      return 0;
    }
    if (arg == "-v" || arg == "--version") {
      printVersion();
      return 0;
    }
  }

  // 配置参数获取策略:
  //   1. 当前目录存在 ChatServer.conf 时,先加载为默认配置(无命令行参数即使用它)
  //   2. 再解析命令行参数,命令行优先级更高,可覆盖配置文件中的同名参数
  {
    std::ifstream confFile("ChatServer.conf");
    if (confFile.good()) {
      std::cout << "从配置文件加载参数: ChatServer.conf" << std::endl;
      gflags::ReadFromFlagsFile("ChatServer.conf", argv[0], true);
    }
  }

  // 解析命令行参数(覆盖配置文件中的同名参数)
  gflags::ParseCommandLineFlags(&argc, &argv, true);

  // 初始化日志(必须在配置校验之前,否则校验中的 ERR 宏会因日志器未初始化而崩溃)
  mylog::log_settings settings;
  settings.level = logLevelToInt(FLAGS_log_level);
  settings.path = "stdout";
  mylog::log_init("AIChatServer", settings);

  // 从环境变量读取云端大模型 API Key
  const std::string deepseekKey = getEnv(kEnvDeepSeekAPIKey);
  const std::string chatGPTKey = getEnv(kEnvChatGPTAPIKey);
  const std::string geminiKey = getEnv(kEnvGeminiAPIKey);

  // 配置参数安全检查
  if (!validateConfig(FLAGS_temperature, FLAGS_max_tokens, deepseekKey,
                      chatGPTKey, geminiKey, FLAGS_ollama_model_name,
                      FLAGS_ollama_model_desc, FLAGS_ollama_endpoint)) {
    ERR("请输入 ./AIChatServer -h 或者 ./AIChatServer --help 查看使用说明");
    return EXIT_FAILURE;
  }

  // 组装 ServerConfig
  ai_chat_server::ServerConfig config;
  config.host = FLAGS_host;
  config.port = FLAGS_port;
  config.logLevel = toUpper(FLAGS_log_level);
  config.temperature = FLAGS_temperature;
  config.maxTokens = FLAGS_max_tokens;
  config.reasoningEffort = FLAGS_reasoning_effort;
  config.proxy = FLAGS_proxy;
  config.deepseekAPIKey = deepseekKey;
  config.chatGPTAPIKey = chatGPTKey;
  config.geminiAPIKey = geminiKey;
  config.ollamaModelName = FLAGS_ollama_model_name;
  config.ollamaModelDesc = FLAGS_ollama_model_desc;
  config.ollamaEndpoint = FLAGS_ollama_endpoint;

  // 显示当前配置
  INF("AIChatServer 启动配置:");
  INF("  版本: {}", kVersion);
  INF("  主机: {}", config.host);
  INF("  端口: {}", config.port);
  INF("  日志级别: {}", config.logLevel);
  INF("  温度值: {}", config.temperature);
  INF("  最大Token: {}", config.maxTokens);
  INF("  推理强度: {}", (config.reasoningEffort.empty() ? "默认" : config.reasoningEffort));
  INF("  HTTP代理: {}", (config.proxy.empty() ? "未设置" : config.proxy));
  INF("  DeepSeek API Key: {}", (config.deepseekAPIKey.empty() ? "未设置" : "已设置"));
  INF("  ChatGPT API Key: {}", (config.chatGPTAPIKey.empty() ? "未设置" : "已设置"));
  INF("  Gemini API Key: {}", (config.geminiAPIKey.empty() ? "未设置" : "已设置"));
  INF("  Ollama 模型: {}", (config.ollamaModelName.empty() ? "未设置" : config.ollamaModelName));
  INF("  Ollama 模型描述: {}", (config.ollamaModelDesc.empty() ? "未设置" : config.ollamaModelDesc));
  INF("  Ollama 端点: {}", (config.ollamaEndpoint.empty() ? "未设置" : config.ollamaEndpoint));
  // 注册信号处理器,支持 Ctrl+C / kill 优雅退出
  std::signal(SIGINT, signalHandler);
  std::signal(SIGTERM, signalHandler);

  // 启动服务器
  ai_chat_server::ChatServer server(config);
  if (!server.Start()) {
    ERR("服务器启动失败");
    return EXIT_FAILURE;
  }
  INF("AIChatServer started on {}:{}", FLAGS_host, FLAGS_port);

  // 阻塞直到收到退出信号
  while (g_running.load()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
  }

  server.Stop();
  INF("AIChatServer stopped");
  return 0;
}