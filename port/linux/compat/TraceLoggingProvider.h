#pragma once
#define TRACELOGGING_DECLARE_PROVIDER(x)
#define TRACELOGGING_DEFINE_PROVIDER(...) int g_dummyTraceProvider __attribute__((unused))
#define TraceLoggingRegister(x) (0)
#define TraceLoggingUnregister(x) (void)0
#define TraceLoggingProviderEnabled(p, level, kw) (0)
#define WINEVENT_LEVEL_VERBOSE 5
#define WINEVENT_LEVEL_INFO 4
#define TraceLoggingWrite(...) (void)0
#define TraceLoggingWriteTagged(...) (void)0
#define TraceLoggingOptionMicrosoftTelemetry() 0
#define TraceLoggingLevel(k) 0
#define TraceLoggingKeyword(k) 0
#define TraceLoggingString(...) 0
#define TraceLoggingWideString(...) 0
#define TraceLoggingUtf8String(...) 0
#define TraceLoggingBool(...) 0
#define TraceLoggingInt8(...) 0
#define TraceLoggingUInt8(...) 0
#define TraceLoggingInt16(...) 0
#define TraceLoggingUInt16(...) 0
#define TraceLoggingInt32(...) 0
#define TraceLoggingUInt32(...) 0
#define TraceLoggingInt64(...) 0
#define TraceLoggingUInt64(...) 0
#define TraceLoggingHexUInt32(...) 0
#define TraceLoggingHexUInt64(...) 0
#define TraceLoggingValue(...) 0
#define TraceLoggingActivity(...) 0
#define TraceLoggingOpenActivity(...) 0
#define TraceLoggingCloseActivity(...) 0
#define TraceLoggingGuid(...) 0
#define TraceLoggingFloat64(...) 0
#define TraceLoggingCountedUtf8String(...) 0
#define TraceLoggingCountedWideString(...) 0
#define TraceLoggingStruct(...) 0
#define TRACE_LEVEL_INFORMATION 4
#define TRACE_LEVEL_VERBOSE 5
#define TRACE_LEVEL_WARNING 2
#define TRACE_LEVEL_ERROR 1
