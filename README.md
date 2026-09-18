# ChatSDK 使用手册

> 项目仓库：<https://gitee.com/Mercury1000/ai-model-access-tech.git>

---

## 1. ChatSDK 介绍

ChatSDK 是一款基于 C++ 语言实现的大模型接入库，目前支持：

- 已接入 `deepseek-chat`、`gpt-5.5`、`gemini-3.6-flash` 云端模型
- 支持 Ollama 本地接入 `deepseek-r1:1.5b` 模型
- 支持多轮聊天，全量消息和流式消息
- 支持会话管理：获取历史会话、获取历史会话消息
- 使用 SQLite 对会话数据进行持久化存储
- 支持 HTTP 代理配置（`host:port` 格式）
- 支持 AI 推理强度配置（`low` / `medium` / `high`）

---

## 2. ChatSDK 获取

```bash
git clone https://gitee.com/Mercury1000/ai-model-access-tech.git
```

目录结构：

```
.
├── sdk                          # SDK 源码
│   ├── CMakeLists.txt
│   ├── include
│   │   ├── ChatSDK.h            # 对外主入口类
│   │   ├── common.h             # 公共数据结构（Config / Message / Session 等）
│   │   ├── ChatGPTProvider.h    # GPT 模型 Provider
│   │   ├── DeepSeekProvider.h   # DeepSeek 模型 Provider
│   │   ├── GeminiProvider.h     # Gemini 模型 Provider
│   │   ├── OllamaLLMProvider.h  # Ollama 本地模型 Provider
│   │   ├── LLMManager.h         # 模型管理器
│   │   ├── LLMProvider.h        # Provider 抽象基类
│   │   ├── DataManager.h        # SQLite 数据持久化
│   │   ├── SessionManager.h     # 会话管理
│   │   └── util
│   │       └── log.h            # 日志封装（mylog）
│   └── src
│       ├── ChatSDK.cpp
│       ├── ChatGPTProvider.cpp
│       ├── DeepSeekProvider.cpp
│       ├── GeminiProvider.cpp
│       ├── OllamaLLMProvider.cpp
│       ├── LLMManager.cpp
│       ├── DataManager.cpp
│       ├── SessionManager.cpp
│       └── util
│           └── log.cpp
└── test                         # 单元测试 / 示例（testLLM）
```

---

## 3. 编译安装 SDK

进入 `sdk` 所在目录，执行如下命令：

```bash
mkdir build && cd build   # 创建 build 目录并进入该目录
cmake ..                  # 编译 ChatSDK，生成 libai_chat_sdk.a 静态库
sudo make install         # 安装到系统目录
```

- 静态库安装位置：`/usr/local/lib`（`libai_chat_sdk.a`）
- 头文件安装位置：`/usr/local/include/ai_chat_sdk`

依赖库：`jsoncpp`、`fmt`、`spdlog`、`sqlite3`、`OpenSSL`（cpp-httplib 的 HTTPS 支持需要 `CPPHTTPLIB_OPENSSL_SUPPORT` 宏）。

---

## 4. 使用说明

### 4.1 类关系

![image-20260918200352148](./image.png)

- `ChatSDK`：对外主入口类，组合 `SessionManager`（会话管理）与 `LLMManager`（模型管理）
- `Config`：模型公共配置基类，`APIConfig`（云端 API 模型）与 `OllamaConfig`（本地模型）继承自它
- 模型接入实现采用策略模式：以`LLMProvider`为抽象基类，分别接入具体模型`DeepSeekProvider` / `ChatGPTProvider` / `GeminiProvider` / `OllamaLLMProvider` 

### 4.2 ChatSDK 接口介绍

在程序中使用 ChatSDK 库时，主要通过 `ChatSDK` 类与库交互：

```cpp
#include <ai_chat_sdk/ChatSDK.h>
```

| 接口 | 功能 | 参数 | 返回值 |
|---|---|---|---|
| `bool initModels(const std::vector<std::shared_ptr<Config>> &configs)` | 初始化所支持的模型 | `configs` - 所有支持的模型配置 | 初始化成功返回 `true`，否则 `false` |
| `std::string createSession(const std::string &modelname)` | 为 `modelname` 模型创建会话 | `modelname` - 模型名称 | 返回会话 ID |
| `std::shared_ptr<Session> getSession(const std::string &sessionid)` | 获取 `sessionid` 对应的会话信息 | `sessionid` - 会话 ID | 会话信息 |
| `std::vector<std::string> getSessionList() const` | 获取所有会话 ID | - | 所有会话 ID 列表 |
| `bool deleteSession(const std::string &sessionid)` | 删除会话 | `sessionid` - 会话 ID | 删除成功返回 `true`，否则 `false` |
| `std::vector<ModelInfo> getAvailableModels() const` | 获取已接入的模型列表 | - | 模型信息列表 |
| `std::string sendMessage(const std::string &sessionId, const std::string &message)` | 发送消息，模型生成所有回复后一次性返回 | `sessionId` - 会话 ID；`message` - 消息内容 | 模型的完整回复 |
| `std::string sendMessageStream(const std::string &sessionId, const std::string &message, std::function<void(const std::string &, bool)> callback)` | 发送消息，流式响应（生成一点返回一点） | `sessionId` - 会话 ID；`message` - 消息内容；`callback` - 增量数据回调（参数 1 为增量内容，参数 2 为是否结束） | 模型的完整回复 |

> 会话历史消息通过 `sdk._sessionManager.getHistoryMessages(sessionId)` 获取（`SessionManager` 为 `ChatSDK` 的公开成员）。

### 4.3 数据结构说明

相关数据结构定义在 `sdk/include/common.h`：

```cpp
namespace ai_chat_sdk {

// 消息
struct Message {
  std::string _messageId;
  std::string _role;      // user / assistant
  std::string _content;
  std::time_t _timestamp; // 消息时间戳
};

// 模型公共配置
struct Config {
  std::string _modelName;       // 模型名称
  double _temperature = 0.7;    // 温度参数（随机性）
  int _maxTokens = 2048;        // 最大生成令牌数
  std::string _endpoint;        // API endpoint
  std::string _reasoningEffort; // AI推理强度（low/medium/high，空=默认）
};

// 云端 API 模型配置
struct APIConfig : public Config {
  std::string _apiKey;                    // API 密钥
  std::string _proxy;                     // 代理地址（host:port，空=直连）
};

// Ollama 本地模型配置
struct OllamaConfig : public Config {
  std::string _modelDesc;                 // 模型描述
};

// 模型信息
struct ModelInfo {
  std::string _modelName;
  std::string _modelDesc;
  std::string _provider;
  std::string _endpoint;
  bool _isAvailable = false;
};

// 会话
struct Session {
  std::string _sessionId;
  std::string _modelName;
  std::vector<Message> _messages;
  std::time_t _createdAt;
  std::time_t _updatedAt;
};

} // namespace ai_chat_sdk
```

### 4.4 快速上手

下面是一个完整的可编译示例：初始化全部 4 个模型，创建会话并流式聊天。

```cpp
#include <iostream>
#include <memory>
#include <cstdlib>

#include <ai_chat_sdk/ChatSDK.h>
#include <ai_chat_sdk/util/log.h>

using ai_chat_sdk::ChatSDK;
using ai_chat_sdk::APIConfig;
using ai_chat_sdk::OllamaConfig;

// 流式发送消息
void sendMessageStream(ChatSDK &chatSDK, const std::string &sessionId) {
  std::cout << "-----------发送消息-----------" << std::endl;
  std::cout << "user消息 > ";
  std::string message;
  std::getline(std::cin, message);
  std::cout << "-----------发送消息完成-----------" << std::endl;

  chatSDK.sendMessageStream(sessionId, message, [](const std::string &response,
                                                   bool done) {
    std::cout << "assistant消息: " << response << std::endl;
    if (done) {
      std::cout << "-------------接收消息完成-------------" << std::endl;
    }
  });
}

int main(int argc, char *argv[]) {
  mylog::log_init("aiChatServer");

  ChatSDK chatSDK;

  // ---------- 1. DeepSeek（云端 API）----------
  auto deepseekConfig = std::make_shared<APIConfig>();
  deepseekConfig->_modelName = "deepseek-chat";
  deepseekConfig->_endpoint = "https://api.deepseek.com";
  const char *deepseekKey = std::getenv("deepseek_apikey");
  if (deepseekKey == nullptr || *deepseekKey == '\0') {
    std::cerr << "请先设置环境变量 deepseek_apikey" << std::endl;
    return -1;
  }
  deepseekConfig->_apiKey = deepseekKey;
  deepseekConfig->_temperature = 0.7;
  deepseekConfig->_maxTokens = 2048;
  // deepseekConfig->_reasoningEffort = "medium"; // 可选：AI推理强度


  // 初始化模型
  if (!chatSDK.initModels(
          {deepseekConfig})) {
    std::cerr << "模型初始化失败" << std::endl;
    return -1;
  }

  // 创建会话（指定使用哪个模型）
  std::cout << "-------------创建会话-------------" << std::endl;
  std::string sessionId = chatSDK.createSession("deepseek-chat");
  std::cout << "创建会话成功, 会话ID: " << sessionId << std::endl;

  int userOP = 1;
  while (true) {
    std::cout << "-------1. send message   0. exit-------------" << std::endl;
    std::cin >> userOP;
    if (userOP == 0) {
      break;
    }
    getchar();
    sendMessageStream(chatSDK, sessionId);
  }

  // 获取历史消息
  auto messages = chatSDK._sessionManager.getHistoryMessages(sessionId);
  for (const auto &msg : messages) {
    std::cout << msg._role << ": " << msg._content << std::endl;
  }

  std::cout << "-------------程序退出-------------" << std::endl;
  return 0;
}
```

**在源码目录下创建 `CMakeLists.txt`，按如下规则配置：**

```cmake
# 项目名称
project(AIChatDemo)

# 设置C++标准，使用C++17标准进行编译
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置构建类型为Debug
set(CMAKE_BUILD_TYPE Debug)

# 添加可执行文件
add_executable(AIChatDemo cmdChatDemo.cpp)

# 查找OpenSSL包
find_package(OpenSSL REQUIRED)
include_directories(${OPENSSL_INCLUDE_DIR})

# 设置库目录（ai_chat_sdk 静态库所在位置）
link_directories(/usr/local/lib)

# 链接SDK及依赖库
target_link_libraries(AIChatDemo PRIVATE
    ai_chat_sdk
    fmt
    jsoncpp
    OpenSSL::SSL
    OpenSSL::Crypto
    gflags
    spdlog
    sqlite3
)
```

编译命令：

```bash
mkdir build && cd build   # 构建 build 目录，并进入 build 目录
cmake ..                  # 生成构建系统文件
make                      # 对程序进行编译
```


