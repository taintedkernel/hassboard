#include "logger.h"
#include "datetime.h"

#include <stdio.h>
#include <stdlib.h>

FILE *logger;

void initLogger()
{
  if (LOG_TO_FILE) {
    logger = fopen(LOG_PATH, "w+");
  }
}

void shutdownLogger()
{
  if (LOG_TO_FILE) {
    fclose(logger);
  }
}

void _fatal(const char *fmt, ...)
{
  va_list argptr;
  va_start(argptr, fmt);
  __logHelper(TERM_MAGENTA "[FATAL]  ", fmt, argptr);
  va_end(argptr);
  exit(-1);
}

void _error(const char *fmt, ...)
{
  va_list argptr;
  va_start(argptr, fmt);
  __logHelper(TERM_RED "[err]  ", fmt, argptr);
  va_end(argptr);
}

void _warn(const char *fmt, ...)
{
  va_list argptr;
  va_start(argptr, fmt);
  __logHelper(TERM_YELLOW "[warn] ", fmt, argptr);
  va_end(argptr);
}

void _log(const char *fmt, ...)
{
  va_list argptr;
  va_start(argptr, fmt);
  __logHelper(TERM_BLUE "[info] ", fmt, argptr);
  va_end(argptr);
}

void _debug(const char *fmt, ...)
{
  va_list argptr;
  va_start(argptr, fmt);
  __logHelper("[dbg]  ", fmt, argptr);
  va_end(argptr);
}


void _fatal(std::string fmt, ...)
{
  va_list argptr;
  va_start(argptr, fmt);
  __logHelper(TERM_MAGENTA "[FATAL]  ", fmt.c_str(), argptr);
  va_end(argptr);
  exit(-1);
}

void _error(std::string fmt, ...)
{
  va_list argptr;
  va_start(argptr, fmt);
  __logHelper(TERM_RED "[err]  ", fmt.c_str(), argptr);
  va_end(argptr);
}

void _warn(std::string fmt, ...)
{
  va_list argptr;
  va_start(argptr, fmt);
  __logHelper(TERM_YELLOW "[warn] ", fmt.c_str(), argptr);
  va_end(argptr);
}

void _log(std::string fmt, ...)
{
  va_list argptr;
  va_start(argptr, fmt);
  __logHelper(TERM_BLUE "[info] ", fmt.c_str(), argptr);
  va_end(argptr);
}

void _debug(std::string fmt, ...)
{
  va_list argptr;
  va_start(argptr, fmt);
  __logHelper("[dbg]  ", fmt.c_str(), argptr);
  va_end(argptr);
}

void __logHelper(const char *header, const char *fmt, va_list argptr)
{
  // TODO: This can be cleaned up and modified to a single stream
  va_list consoleArgs;
  va_copy(consoleArgs, argptr);
  printf("%s %s%s", timestamp(), header, TERM_DEFAULT);
  vprintf(fmt, consoleArgs);
  va_end(consoleArgs);
  printf("\n");

  if (LOG_TO_FILE) {
    va_list fileArgs;
    va_copy(fileArgs, argptr);
    fprintf(logger, "%s %s%s", timestamp(), header, TERM_DEFAULT);
    vfprintf(logger, fmt, fileArgs);
    va_end(fileArgs);
    fprintf(logger, "\n");
    fflush(logger);
  }
}

// https://stackoverflow.com/questions/1666802/is-there-a-class-macro-in-c
std::string methodName(const std::string& prettyFunction, std::string arg)
{
    size_t colons = prettyFunction.find("::");
    size_t begin = prettyFunction.substr(0, colons).rfind(" ") + 1;
    size_t end = prettyFunction.rfind("(") - begin;

    return prettyFunction.substr(begin, end) + "(" + arg + ")";
}
