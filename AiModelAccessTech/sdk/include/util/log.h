/*
    日志操作封装
        1.包含头文件
        2.定义命名空间
        3.声明全局日志器
        4.声明日志配置结构体
        5.声明全局日志器初始化接口
        6.封装日志输出宏
*/
#pragma once

#include <spdlog/async.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

namespace mylog {
// 声明全局日志器
extern std::shared_ptr<spdlog::logger> g_logger;

// 声明日志配置结构体
struct log_settings {
  bool async = false; //  是否启用异步日志
  int level = 1;      //  日志输出等级: 1-debug;2-info;3-warn;4-error; 6-off
  std::string format =
      "[%H:%M:%S][%n][%-7l]: %v"; //  日志输出格式 [%H:%M:%S][%-7l]: %v
  std::string path = "stdout";    //  日志输出目标 stdout
};

// 声明全局日志器初始化接口
extern void log_init(const std::string &logger_name,
                     const log_settings &config = log_settings());

// 封装日志输出宏
#define FMT_PREFIX std::string("[{:>10}:{:<4d}]: ")
#define TRACE(fmt, ...)                                                        \
  mylog::g_logger->trace(FMT_PREFIX + fmt, __FILE__, __LINE__, ##__VA_ARGS__)
#define DBG(fmt, ...)                                                          \
  mylog::g_logger->debug(FMT_PREFIX + fmt, __FILE__, __LINE__, ##__VA_ARGS__)
#define INF(fmt, ...)                                                          \
  mylog::g_logger->info(FMT_PREFIX + fmt, __FILE__, __LINE__, ##__VA_ARGS__)
#define WRN(fmt, ...)                                                          \
  mylog::g_logger->warn(FMT_PREFIX + fmt, __FILE__, __LINE__, ##__VA_ARGS__)
#define ERR(fmt, ...)                                                          \
  mylog::g_logger->error(FMT_PREFIX + fmt, __FILE__, __LINE__, ##__VA_ARGS__)
#define CRIT(fmt, ...)                                                         \
  mylog::g_logger->critical(FMT_PREFIX + fmt, __FILE__, __LINE__, ##__VA_ARGS__)

} // namespace mylog