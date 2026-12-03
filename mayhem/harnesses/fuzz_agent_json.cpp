// Fuzz the agent server's JSON / JSON-RPC protocol layer (src/agent/protocol/agent_protocol.cpp):
// every request line a client sends to the dosbox-x agent server goes through
// AGENT_ParseJsonRpcRequest, which uses AGENT_ParseJson; responses are built with the serializers.
#include "agent/agent_protocol.h"
#include <cstddef>
#include <cstdint>
#include <string>

using namespace dosbox_agent;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const std::string in(reinterpret_cast<const char*>(data), size);

    JsonValue value;
    std::string error;
    if (AGENT_ParseJson(in, &value, &error)) {
        const std::string ser = AGENT_SerializeJson(value);
        const std::string canon = AGENT_CanonicalJson(value);
        // Round trip: what the serializer emits must parse back.
        JsonValue again;
        std::string error2;
        if (!AGENT_ParseJson(ser, &again, &error2)) __builtin_trap();
        if (AGENT_CanonicalJson(again) != canon) __builtin_trap();
        AGENT_MakeJsonRpcResult(JsonValue::Null(), value);
        AGENT_MakeJsonRpcError(value, -32600, "x", &value);
    }

    JsonRpcRequest request;
    JsonRpcParseError kind;
    std::string rpc_error;
    if (AGENT_ParseJsonRpcRequest(in, &request, &kind, &rpc_error)) {
        AGENT_MakeJsonRpcResult(request.id, request.params);
    }
    return 0;
}
