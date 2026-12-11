// clap_test: a minimal CLAP host that checks the Ghost Echoes CLAP.   clap_test "Ghost Echoes.clap"
#include <clap/clap.h>
#include <dlfcn.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int fails = 0;
#define CHECK(c, ...) do { if (c) { std::printf("PASS  "); } else { std::printf("FAIL  "); ++fails; } std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

static int rescans = 0;
static void h_rescan(const clap_host_t*, clap_param_rescan_flags) { ++rescans; }
static void h_clear(const clap_host_t*, clap_id, clap_param_clear_flags) {}
static void h_req_flush(const clap_host_t*) {}
static const clap_host_params_t hostParams = { h_rescan, h_clear, h_req_flush };
static const void* h_ext(const clap_host_t*, const char* id) { return !std::strcmp(id, CLAP_EXT_PARAMS) ? &hostParams : nullptr; }
static void h_noop(const clap_host_t*) {}
static clap_host_t host = { CLAP_VERSION_INIT, nullptr, "clap_test", "ECHOSCAPE", "", "1.0", h_ext, h_noop, h_noop, h_noop };

// event lists
struct InEvents { std::vector<std::vector<uint8_t>> evs; clap_input_events_t list; };
static uint32_t in_size(const clap_input_events_t* l) { return (uint32_t)static_cast<InEvents*>(l->ctx)->evs.size(); }
static const clap_event_header_t* in_get(const clap_input_events_t* l, uint32_t i)
{ return reinterpret_cast<const clap_event_header_t*>(static_cast<InEvents*>(l->ctx)->evs[i].data()); }
struct OutEvents { int count = 0; std::vector<std::pair<clap_id, double>> values; clap_output_events_t list; };
static bool out_push(const clap_output_events_t* l, const clap_event_header_t* h)
{
    auto* o = static_cast<OutEvents*>(l->ctx);
    ++o->count;
    if (h->type == CLAP_EVENT_PARAM_VALUE) { auto* v = reinterpret_cast<const clap_event_param_value_t*>(h); o->values.push_back({ v->param_id, v->value }); }
    return true;
}
static void addParam(InEvents& in, clap_id id, double v, uint32_t time = 0)
{
    clap_event_param_value_t e {};
    e.header.size = sizeof e; e.header.time = time; e.header.space_id = CLAP_CORE_EVENT_SPACE_ID; e.header.type = CLAP_EVENT_PARAM_VALUE;
    e.param_id = id; e.note_id = -1; e.port_index = -1; e.channel = -1; e.key = -1; e.value = v;
    std::vector<uint8_t> b(sizeof e); std::memcpy(b.data(), &e, sizeof e); in.evs.push_back(b);
}

struct Buf { std::vector<uint8_t> d; size_t rd = 0; };
static int64_t os_write(const clap_ostream_t* s, const void* b, uint64_t n) { auto* B = static_cast<Buf*>(s->ctx); B->d.insert(B->d.end(), (const uint8_t*)b, (const uint8_t*)b + n); return (int64_t)n; }
static int64_t is_read(const clap_istream_t* s, void* b, uint64_t n)
{ auto* B = static_cast<Buf*>(s->ctx); size_t k = std::min<size_t>(n, B->d.size() - B->rd); std::memcpy(b, B->d.data() + B->rd, k); B->rd += k; return (int64_t)k; }

// preset-discovery indexer / receiver
static int locations = 0, presets = 0;
static std::vector<std::string> presetNames;
static bool ix_ft(const clap_preset_discovery_indexer_t*, const clap_preset_discovery_filetype_t*) { return true; }
static bool ix_loc(const clap_preset_discovery_indexer_t*, const clap_preset_discovery_location_t* l) { ++locations; return l->kind == CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN && l->location == nullptr; }
static bool ix_sp(const clap_preset_discovery_indexer_t*, const clap_preset_discovery_soundpack_t*) { return true; }
static const void* ix_ext(const clap_preset_discovery_indexer_t*, const char*) { return nullptr; }
static void r_err(const clap_preset_discovery_metadata_receiver_t*, int32_t, const char*) {}
static bool r_begin(const clap_preset_discovery_metadata_receiver_t*, const char* name, const char*) { ++presets; presetNames.push_back(name); return true; }
static void r_pid(const clap_preset_discovery_metadata_receiver_t*, const clap_universal_plugin_id_t*) {}
static void r_str(const clap_preset_discovery_metadata_receiver_t*, const char*) {}
static void r_flags(const clap_preset_discovery_metadata_receiver_t*, uint32_t) {}
static void r_ts(const clap_preset_discovery_metadata_receiver_t*, clap_timestamp, clap_timestamp) {}
static void r_kv(const clap_preset_discovery_metadata_receiver_t*, const char*, const char*) {}

struct Run
{
    const clap_plugin_t* p; const clap_plugin_params_t* params;
    double sr; int64_t pos = 0;
    std::vector<float> L, R;
    // render n frames of input (in) with transport at 120 BPM playing
    void render(const std::vector<float>& inL, InEvents* ev = nullptr, OutEvents* outEv = nullptr)
    {
        const uint32_t B = 256;
        L.assign(inL.size(), 0); R.assign(inL.size(), 0);
        std::vector<float> iL(B), iR(B), oL(B), oR(B);
        InEvents empty; empty.list = { &empty, in_size, in_get };
        OutEvents dropOut; dropOut.list = { &dropOut, out_push };
        for (size_t i = 0; i < inL.size(); i += B)
        {
            uint32_t n = (uint32_t)std::min<size_t>(B, inL.size() - i);
            std::memcpy(iL.data(), &inL[i], n * 4); std::memcpy(iR.data(), &inL[i], n * 4);
            float* ip[2] = { iL.data(), iR.data() }; float* op[2] = { oL.data(), oR.data() };
            clap_audio_buffer_t ib {}; ib.data32 = ip; ib.channel_count = 2;
            clap_audio_buffer_t ob {}; ob.data32 = op; ob.channel_count = 2;
            clap_event_transport_t t {};
            t.header.size = sizeof t; t.header.type = CLAP_EVENT_TRANSPORT; t.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
            t.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_TIME_SIGNATURE;
            t.tempo = 120.0; t.song_pos_beats = (clap_beattime)std::llround(pos / sr * 2.0 * CLAP_BEATTIME_FACTOR); t.tsig_num = 4; t.tsig_denom = 4;
            clap_process_t pr {};
            pr.steady_time = pos; pr.frames_count = n; pr.transport = &t;
            pr.audio_inputs = &ib; pr.audio_inputs_count = 1; pr.audio_outputs = &ob; pr.audio_outputs_count = 1;
            pr.in_events = (ev && i == 0) ? &ev->list : &empty.list;
            pr.out_events = outEv ? &outEv->list : &dropOut.list;
            p->process(p, &pr);
            std::memcpy(&L[i], oL.data(), n * 4); std::memcpy(&R[i], oR.data(), n * 4);
            pos += n;
        }
    }
};

int main(int argc, char** argv)
{
    void* h = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!h) { std::printf("FAIL  dlopen: %s\n", dlerror()); return 1; }
    auto* entry = (const clap_plugin_entry_t*)dlsym(h, "clap_entry");
    CHECK(entry && entry->init(argv[1]), "clap_entry found and init");
    auto* fac = (const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
    CHECK(fac && fac->get_plugin_count(fac) == 1, "plugin factory with 1 plugin");
    const clap_plugin_descriptor_t* d = fac->get_plugin_descriptor(fac, 0);
    std::printf("INFO  %s / %s / %s / %s; features:", d->id, d->name, d->vendor, d->version);
    for (const char* const* f = d->features; *f; ++f) std::printf(" %s", *f);
    std::printf("\n");

    // preset discovery
    auto* pdf = (const clap_preset_discovery_factory_t*)entry->get_factory(CLAP_PRESET_DISCOVERY_FACTORY_ID);
    CHECK(pdf && pdf->count(pdf) == 1, "preset discovery factory");
    clap_preset_discovery_indexer_t ix { CLAP_VERSION_INIT, "clap_test", "", "", "", nullptr, ix_ft, ix_loc, ix_sp, ix_ext };
    auto* prov = pdf->create(pdf, &ix, pdf->get_descriptor(pdf, 0)->id);
    CHECK(prov && prov->init(prov) && locations == 1, "provider declares one in-plugin location");
    clap_preset_discovery_metadata_receiver_t rc { nullptr, r_err, r_begin, r_pid, r_str, r_flags, r_str, r_str, r_ts, r_str, r_kv };
    prov->get_metadata(prov, CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN, nullptr, &rc);
    CHECK(presets == 33, "preset discovery lists %d presets (first '%s', last '%s')", presets, presetNames.front().c_str(), presetNames.back().c_str());
    prov->destroy(prov);

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const clap_plugin_t* p = fac->create_plugin(fac, &host, d->id);
        CHECK(p && p->init(p), "create + init (%.0f Hz)", sr);
        auto* params = (const clap_plugin_params_t*)p->get_extension(p, CLAP_EXT_PARAMS);
        auto* state = (const clap_plugin_state_t*)p->get_extension(p, CLAP_EXT_STATE);
        auto* ports = (const clap_plugin_audio_ports_t*)p->get_extension(p, CLAP_EXT_AUDIO_PORTS);
        auto* pload = (const clap_plugin_preset_load_t*)p->get_extension(p, CLAP_EXT_PRESET_LOAD);
        CHECK(params && state && ports && pload, "params, state, audio-ports, preset-load extensions");
        if (sr == 44100.0)
        {
            CHECK(params->count(p) == 23, "23 params (22 + Preset): %u", params->count(p));
            clap_param_info_t inf; char txt[64]; double v;
            for (uint32_t i = 0; i < params->count(p); ++i)
            {
                params->get_info(p, i, &inf); params->get_value(p, inf.id, &v); params->value_to_text(p, inf.id, v, txt, sizeof txt);
                if (i < 4 || i >= 20) std::printf("INFO    param %u id %u '%s' [%g..%g] = %s\n", i, inf.id, inf.name, inf.min_value, inf.max_value, txt);
            }
            CHECK(ports->count(p, true) == 1 && ports->count(p, false) == 1, "1 stereo in, 1 stereo out");
        }
        CHECK(p->activate(p, sr, 32, 4096), "activate");
        p->start_processing(p);
        Run run { p, params, sr };

        // echo timing: Clean, Mix 100 %, 1/8 note, no feedback, an impulse at 0.1 s; at 120 BPM the echo is 0.25 s later
        InEvents ev; ev.list = { &ev, in_size, in_get };
        addParam(ev, 1, 0); addParam(ev, 2, 0); addParam(ev, 3, 100); addParam(ev, 20, 5); addParam(ev, 21, 0);
        std::vector<float> in((size_t)(sr * 1.0), 0.0f);
        in[(size_t)(sr * 0.1)] = 1.0f;
        run.render(in, &ev);
        size_t best = 0; float bv = 0;
        for (size_t i = (size_t)(sr * 0.2); i < run.L.size(); ++i) if (std::fabs(run.L[i]) > bv) { bv = std::fabs(run.L[i]); best = i; }
        double ms = (best - sr * 0.1) / sr * 1000.0;
        CHECK(std::fabs(ms - 250.0) < 2.0, "echo lands %.1f ms after the hit (1/8 at 120 BPM = 250 ms)", ms);

        // presets through the Preset param: the plugin reports every value back
        InEvents ev2; ev2.list = { &ev2, in_size, in_get };
        addParam(ev2, 100000, 21);   // "Slushwave Haze"
        OutEvents out; out.list = { &out, out_push };
        std::vector<float> loop((size_t)(sr * 2.0), 0.0f);
        for (size_t i = 0; i < loop.size(); ++i) loop[i] = (std::fmod(i / sr, 0.5) < 0.05) ? 0.3f * (float)std::sin(2 * M_PI * 330 * i / sr) : 0.0f;
        run.render(loop, &ev2, &out);
        double mode = -1, fb = -1;
        for (auto& kv : out.values) { if (kv.first == 2) mode = kv.second; if (kv.first == 21) fb = kv.second; }
        CHECK(out.count == 23 && mode == 1 && std::fabs(fb - 70) < 0.01, "Preset param loads 'Slushwave Haze' and reports 23 values (Link, feedback %.0f)", fb);
        bool finite = true; double pk = 0;
        for (size_t i = 0; i < run.L.size(); ++i) { finite &= std::isfinite(run.L[i]) && std::isfinite(run.R[i]); pk = std::fmax(pk, std::fabs(run.L[i])); }
        CHECK(finite && pk > 0.01 && pk < 1.0, "preset renders: finite, peak %.1f dBFS", 20 * std::log10(pk));

        // preset-load extension
        int before = rescans;
        CHECK(pload->from_location(p, CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN, nullptr, "26") && rescans == before + 1,
              "preset-load from_location('26' = Chiptune Arp Echo) + host rescan");
        double v; params->get_value(p, 21, &v);
        CHECK(std::fabs(v - 50) < 0.01, "Chiptune Arp Echo feedback = %.0f", v);

        // state round trip into a second instance
        Buf b; clap_ostream_t os { &b, os_write };
        CHECK(state->save(p, &os), "state save (%zu bytes)", b.d.size());
        const clap_plugin_t* q = fac->create_plugin(fac, &host, d->id);
        q->init(q);
        auto* qstate = (const clap_plugin_state_t*)q->get_extension(q, CLAP_EXT_STATE);
        auto* qparams = (const clap_plugin_params_t*)q->get_extension(q, CLAP_EXT_PARAMS);
        clap_istream_t is { &b, is_read };
        bool same = qstate->load(q, &is);
        for (uint32_t i = 0; i < 22; ++i) { double a, c; params->get_value(p, i, &a); qparams->get_value(q, i, &c); same &= std::fabs(a - c) < 1e-4; }
        double pa, pq; params->get_value(p, 100000, &pa); qparams->get_value(q, 100000, &pq);
        CHECK(same && pa == pq, "state loads into a new instance: all values and the preset match");
        q->destroy(q);

        p->stop_processing(p);
        p->deactivate(p);
        p->destroy(p);
    }
    entry->deinit();
    std::printf("%s (%d failures)\n", fails ? "RESULT: FAIL" : "RESULT: PASS", fails);
    return fails ? 1 : 0;
}
