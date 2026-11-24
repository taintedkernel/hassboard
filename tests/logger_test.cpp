#include "logger.h"

#include <array>
#include <cassert>
#include <cstdio>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

extern FILE *logger;

char *timestamp()
{
  static char value[] = "2026-11-23 00:00:00";
  return value;
}

std::string readOutput(FILE *stream)
{
  std::rewind(stream);
  std::string output;
  std::array<char, 256> buffer;
  size_t count;
  while ((count = std::fread(buffer.data(), 1, buffer.size(), stream)) > 0)
    output.append(buffer.data(), count);
  return output;
}

void checkOutput(FILE *capture, const std::string& expected)
{
  const auto console = readOutput(capture);
  assert(console == expected);
  if (LOG_TO_FILE)
    assert(readOutput(logger) == console);
}

void resetFileOutput()
{
  if (LOG_TO_FILE) {
    assert(std::fflush(logger) == 0);
    assert(ftruncate(fileno(logger), 0) == 0);
    std::rewind(logger);
  }
}

void testFormattedMessages()
{
  using CLogger = void (*)(const char *, ...);
  using StringLogger = void (*)(std::string, ...);
  const std::array<CLogger, 4> cLoggers{_error, _warn, _log, _debug};
  const std::array<StringLogger, 4> stringLoggers{_error, _warn, _log, _debug};
  const std::array<const char *, 4> headers{
      TERM_RED "[err]  ", TERM_YELLOW "[warn] ", TERM_BLUE "[info] ", "[dbg]  "};

  for (size_t severity = 0; severity < headers.size(); ++severity) {
    for (bool stringFormat : {false, true}) {
      resetFileOutput();
      FILE *capture = std::tmpfile();
      assert(capture != nullptr);
      assert(std::fflush(stdout) == 0);
      const int saved = dup(STDOUT_FILENO);
      assert(saved >= 0);
      assert(dup2(fileno(capture), STDOUT_FILENO) >= 0);

      if (stringFormat)
        stringLoggers[severity](std::string("value=%d float=%.2f text=%s %%"),
            42, 3.25, "done");
      else
        cLoggers[severity]("value=%d float=%.2f text=%s %%", 42, 3.25, "done");

      assert(std::fflush(stdout) == 0);
      assert(dup2(saved, STDOUT_FILENO) >= 0);
      close(saved);
      const auto expected = std::string(timestamp()) + " " + headers[severity] +
          TERM_DEFAULT "value=42 float=3.25 text=done %\n";
      checkOutput(capture, expected);
      std::fclose(capture);
    }
  }
}

void testFatalMessages()
{
  for (bool stringFormat : {false, true}) {
    resetFileOutput();
    FILE *capture = std::tmpfile();
    assert(capture != nullptr);
    assert(std::fflush(stdout) == 0);
    const auto child = fork();
    assert(child >= 0);
    if (child == 0) {
      assert(dup2(fileno(capture), STDOUT_FILENO) >= 0);
      if (stringFormat)
        _fatal(std::string("F%d:%.1f:%s"), 7, 2.5, "ok");
      else
        _fatal("F%d:%.1f:%s", 7, 2.5, "ok");
      _exit(0);
    }

    int status;
    assert(waitpid(child, &status, 0) == child);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 255);
    checkOutput(capture, std::string(timestamp()) + " " +
        TERM_MAGENTA "[FATAL]  " TERM_DEFAULT "F7:2.5:ok\n");
    std::fclose(capture);
  }
}

int main()
{
  initLogger();
  if (LOG_TO_FILE) {
    assert(logger != nullptr);
    std::fclose(logger);
    logger = std::tmpfile();
    assert(logger != nullptr);
  }

  testFormattedMessages();
  testFatalMessages();
  shutdownLogger();
  std::puts(LOG_TO_FILE ? "Logger checks passed: console and file output." :
      "Logger checks passed: console-only output.");
}