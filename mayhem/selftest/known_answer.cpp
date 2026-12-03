// Known-answer tests for the code the mayhem harnesses fuzz (agent JSON/JSON-RPC protocol,
// debugger register parser, ZMBV codec). Prints "PASS <name>" / "FAIL <name>" per check and a
// final "SUMMARY passed=<n> failed=<m>" line; mayhem/test.sh parses those.
#include "agent/agent_protocol.h"
#include "agent/debugger_output_parser.h"
#include <zlib.h>  // zmbv.h uses z_stream without including zlib.h (zmbv.cpp includes it first)
#include "zmbv.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace dosbox_agent;

static int passed = 0, failed = 0;
static void check(bool ok, const char* name)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    (ok ? passed : failed)++;
}

void Msg(const char fmt[], ...) { (void)fmt; }

static void json_tests()
{
    JsonValue v;
    std::string err;
    bool ok = AGENT_ParseJson("{ \"b\" : [1, true, null, \"x\\u0041\"], \"a\":{\"k\":-2.5e3} }", &v, &err);
    check(ok, "json.parse_object");
    check(ok && v.type == JsonType::Object && v.object.size() == 2, "json.object_size");
    const JsonValue* b = ok ? v.Find("b") : nullptr;
    check(b && b->type == JsonType::Array && b->array.size() == 4, "json.array_size");
    check(b && b->array.size() == 4 && b->array[3].type == JsonType::String && b->array[3].text == "xA", "json.unicode_escape");
    check(b && b->array.size() == 4 && b->array[1].type == JsonType::Bool && b->array[1].boolean, "json.bool");
    check(ok && AGENT_CanonicalJson(v) == "{\"a\":{\"k\":-2.5e3},\"b\":[1,true,null,\"xA\"]}", "json.canonical");
    std::printf("  canonical=%s\n", ok ? AGENT_CanonicalJson(v).c_str() : "");
    JsonValue bad;
    check(!AGENT_ParseJson("{\"a\":}", &bad, &err), "json.reject_missing_value");
    check(!AGENT_ParseJson("[1,2", &bad, &err), "json.reject_unterminated");
    check(!AGENT_ParseJson("\"abc", &bad, &err), "json.reject_unterminated_string");

    JsonRpcRequest req;
    JsonRpcParseError kind;
    ok = AGENT_ParseJsonRpcRequest("{\"jsonrpc\":\"2.0\",\"id\":\"r1\",\"method\":\"agent.capabilities\",\"params\":{}}", &req, &kind, &err);
    check(ok && req.method == "agent.capabilities" && req.has_id, "jsonrpc.valid_request");
    ok = AGENT_ParseJsonRpcRequest("{\"method\":\"agent.capabilities\"}", &req, &kind, &err);
    check(!ok && kind == JsonRpcParseError::InvalidRequest, "jsonrpc.missing_version");
    ok = AGENT_ParseJsonRpcRequest("{not json", &req, &kind, &err);
    check(!ok && kind == JsonRpcParseError::ParseError, "jsonrpc.parse_error");

    const std::string res = AGENT_MakeJsonRpcResult(JsonValue::String("r1"), JsonValue::Bool(true));
    check(res.find("\"id\":\"r1\"") != std::string::npos && res.find("\"result\":true") != std::string::npos, "jsonrpc.make_result");
    const std::string e = AGENT_MakeJsonRpcError(JsonValue::Null(), -32600, "Invalid Request");
    check(e.find("\"code\":-32600") != std::string::npos && e.find("Invalid Request") != std::string::npos, "jsonrpc.make_error");
}

static void debugger_tests()
{
    const std::string full = "EAX=0x00000001 EBX=0x00000002 ECX=0x00000003 EDX=0x00000004 ESI=0x00000005 "
                             "EDI=0x00000006 EBP=0x00000007 ESP=0x00000008 CS=0x0001 DS=0x0002 ES=0x0003 "
                             "FS=0x0004 GS=0x0005 SS=0x0006 EIP=0x00000100 FLAGS=0x00000202";
    DebuggerOutputParseResult r = AGENT_ParseDebuggerRegisterOutput(full);
    check(r.complete && r.registers.size() == 16 && r.registers["EIP"] == "0x00000100" && r.registers["SS"] == "0x0006",
          "debugger.complete_dump");
    r = AGENT_ParseDebuggerRegisterOutput(full.substr(0, full.find(" FLAGS")));
    check(!r.complete && r.registers.empty(), "debugger.missing_field");
    r = AGENT_ParseDebuggerRegisterOutput(full + " EAX=0x00000009");
    check(!r.complete && r.registers.empty(), "debugger.duplicate_field");
}

static void zmbv_tests()
{
    const int w = 64, h = 48;  // width % 4 == 0, so Output_UpsideDown_24 adds no row padding
    VideoCodec enc, dec;
    bool ok = enc.SetupCompress(w, h) && dec.SetupDecompress(w, h);
    check(ok, "zmbv.setup");
    const int worksize = enc.NeededSize(w, h, ZMBV_FORMAT_8BPP);
    std::vector<unsigned char> work(worksize > 0 ? worksize : 1);
    std::vector<unsigned char> img(w * h), pal(256 * 4, 0), out(w * h * 3);
    for (int i = 0; i < 256; i++) { pal[i * 4] = i; pal[i * 4 + 1] = 255 - i; pal[i * 4 + 2] = i / 2; }
    bool all = ok && worksize > 0;
    for (int frame = 0; frame < 3 && all; frame++) {
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) img[y * w + x] = (unsigned char)(x * 3 + y * 5 + frame * 7 + ((x / 16) == frame ? 100 : 0));
        all = enc.PrepareCompressFrame(frame == 0 ? 1 : 0, ZMBV_FORMAT_8BPP, (char*)pal.data(), work.data(), worksize);
        for (int y = 0; y < h && all; y++) {
            void* line = &img[y * w];
            enc.CompressLines(1, &line);
        }
        const int len = all ? enc.FinishCompressFrame() : -1;
        all = all && len > 0 && dec.DecompressFrame(work.data(), len);
        if (!all) break;
        dec.Output_UpsideDown_24(out.data());
        for (int y = 0; y < h && all; y++)
            for (int x = 0; x < w && all; x++) {
                const unsigned c = img[(h - 1 - y) * w + x];
                const unsigned char* px = &out[(y * w + x) * 3];
                all = px[0] == pal[c * 4 + 2] && px[1] == pal[c * 4 + 1] && px[2] == pal[c * 4];
            }
        std::printf("  frame %d: %d bytes, match=%d\n", frame, len, all ? 1 : 0);
    }
    check(all, "zmbv.roundtrip_8bpp");
    std::vector<unsigned char> junk(64, 0xff);
    VideoCodec dec2;
    check(dec2.SetupDecompress(w, h) && !dec2.DecompressFrame(junk.data(), (int)junk.size()), "zmbv.reject_bad_keyframe");
}

int main()
{
    json_tests();
    debugger_tests();
    zmbv_tests();
    std::printf("SUMMARY passed=%d failed=%d\n", passed, failed);
    return failed ? 1 : 0;
}
