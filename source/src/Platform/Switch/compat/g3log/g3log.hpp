#pragma once

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <iostream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#ifdef __SWITCH__
#include <switch.h>
#endif

struct LEVELS {
    int value;
    const char *text;
    constexpr LEVELS(int v, const char *t) : value(v), text(t) {}
};

inline constexpr LEVELS DEBUG{100, "DEBUG"};
inline constexpr LEVELS INFO{300, "INFO"};
inline constexpr LEVELS WARNING{500, "WARNING"};
inline constexpr LEVELS FATAL{1000, "FATAL"};

namespace g3 {
    namespace internal {
        inline bool wasFatal(LEVELS const &level) {
            return level.value >= FATAL.value;
        }
    } // namespace internal

    struct LogMessage {
        std::string _file;
        std::string _line;
        std::string _function;
        LEVELS _level{INFO};
        std::string _message;
        std::string _timestamp;

        std::string timestamp() const { return _timestamp; }
        std::string level() const { return _level.text ? _level.text : "INFO"; }
        std::string file() const { return _file; }
        std::string function() const { return _function; }
        std::string line() const { return _line; }
        std::string message() const { return _message; }

        template <typename Formatter>
        std::string toString(Formatter fmt) const {
            return fmt(*this) + _message + "\n";
        }
        std::string toString() const {
            return _timestamp + " " + level() + " [" + _file + "->" + _function + ":" + _line + "]: " + _message + "\n";
        }
    };

    struct LogMessageMover {
        LogMessage _msg;
        explicit LogMessageMover(LogMessage m) : _msg(std::move(m)) {}
        LogMessage const &get() const { return _msg; }
    };

    namespace switch_log {
        using SinkFn = std::function<void(LogMessage const &)>;

        inline std::mutex &Mutex() {
            static std::mutex m;
            return m;
        }

        inline FILE *&LogFile() {
            static FILE *f = nullptr;
            return f;
        }

        inline SinkFn &ScreenSink() {
            static SinkFn fn;
            return fn;
        }

        inline void OpenLogFile(std::string const &path) {
            std::lock_guard<std::mutex> lock(Mutex());
            if (LogFile()) {
                std::fclose(LogFile());
                LogFile() = nullptr;
            }
            LogFile() = std::fopen(path.c_str(), "w");
            if (LogFile()) {
                std::fprintf(LogFile(), "=== OpenNFS Switch Log Started ===\n");
                std::fflush(LogFile());
            }
        }

        inline void CloseLogFile() {
            std::lock_guard<std::mutex> lock(Mutex());
            if (LogFile()) {
                std::fflush(LogFile());
                std::fclose(LogFile());
                LogFile() = nullptr;
            }
        }

        inline void SetScreenSink(SinkFn fn) {
            std::lock_guard<std::mutex> lock(Mutex());
            ScreenSink() = std::move(fn);
        }

        inline std::string MakeTimestamp() {
            std::time_t now = std::time(nullptr);
            std::tm tmBuf{};
            localtime_r(&now, &tmBuf);
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%04d/%02d/%02d %02d:%02d:%02d.000000",
                          tmBuf.tm_year + 1900, tmBuf.tm_mon + 1, tmBuf.tm_mday,
                          tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec);
            return std::string(buf);
        }

        inline const char *BaseName(const char *path) {
            if (!path) return "";
            const char *s1 = std::strrchr(path, '/');
            const char *s2 = std::strrchr(path, '\\');
            const char *p = s1 > s2 ? s1 : s2;
            return p ? p + 1 : path;
        }

        inline void Emit(const char *file, int line, const char *func, LEVELS level, std::string const &msg) {
            LogMessage lm;
            lm._file = BaseName(file);
            lm._line = std::to_string(line);
            lm._function = func ? func : "";
            lm._level = level;
            lm._message = msg;
            lm._timestamp = MakeTimestamp();

            std::string formatted = lm.toString();
            std::lock_guard<std::mutex> lock(Mutex());
            if (LogFile() && level.value >= INFO.value) {
                std::fwrite(formatted.data(), 1, formatted.size(), LogFile());
                if (level.value >= WARNING.value) {
                    std::fflush(LogFile());
                }
            }
#ifdef __SWITCH__
            if (level.value >= WARNING.value) {
                svcOutputDebugString(formatted.data(), formatted.size());
            }
#endif
            if (ScreenSink()) {
                ScreenSink()(lm);
            }
        }
    } // namespace switch_log
} // namespace g3

class LogCapture {
  public:
    LogCapture(const char *file, int line, const char *function, LEVELS level,
               const char *expression = "", int /*fatalSignal*/ = 0, const char * /*dump*/ = nullptr)
        : m_file(file), m_line(line), m_func(function), m_level(level), m_expr(expression ? expression : "") {}

    ~LogCapture() noexcept(false) {
        std::string msg = m_stream.str();
        if (!m_expr.empty()) {
            msg = "CHECK FAILED (" + m_expr + "): " + msg;
        }
        g3::switch_log::Emit(m_file, m_line, m_func, m_level, msg);
        if (m_level.value >= FATAL.value && !std::uncaught_exceptions()) {
            throw std::runtime_error(msg.empty() ? "Fatal OpenNFS check failure" : msg);
        }
    }

    std::ostringstream &stream() { return m_stream; }

    void capturef(const char *fmt, ...) {
        char buf[1024];
        va_list args;
        va_start(args, fmt);
        std::vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        m_stream << buf;
    }

  private:
    const char *m_file;
    int m_line;
    const char *m_func;
    LEVELS m_level;
    std::string m_expr;
    std::ostringstream m_stream;
};

#define LOG(level) LogCapture(__FILE__, __LINE__, __func__, level).stream()

#define LOGF(level, printf_like_message, ...) \
    LogCapture(__FILE__, __LINE__, __func__, level).capturef(printf_like_message, ##__VA_ARGS__)

#define CHECK_F(cond, printf_like_message, ...)                                                    \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            LogCapture(__FILE__, __LINE__, __func__, FATAL, #cond).capturef(printf_like_message, ##__VA_ARGS__); \
        }                                                                                          \
    } while (0)
