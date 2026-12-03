// Fuzz the agent's parser of the internal debugger's register dump
// (src/agent/parser/debugger_output_parser.cpp, AGENT_ParseDebuggerRegisterOutput).
#include "agent/debugger_output_parser.h"
#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const std::string in(reinterpret_cast<const char*>(data), size);
    dosbox_agent::DebuggerOutputParseResult r = dosbox_agent::AGENT_ParseDebuggerRegisterOutput(in);
    (void)r;
    return 0;
}
