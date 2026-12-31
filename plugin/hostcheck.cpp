// Smallest possible Windows VST3 host: loads the plugin as a DAW does, picks Drop C and
// renders raw 48 kHz mono float samples.  hostcheck.exe plugin.vst3 in.f32 out.f32
// x86_64-w64-mingw32-g++ -static -I$DPF_PATH/distrho/src plugin/hostcheck.cpp -o hostcheck.exe
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include "travesty/factory.h"
#include "travesty/component.h"
#include "travesty/audio_processor.h"
#include "travesty/edit_controller.h"

static uint32_t tuningId = 0;
static bool sendTuning = true;
static v3_result V3_API qi(void*, const v3_tuid, void** o) { *o = nullptr; return V3_NO_INTERFACE; }
static uint32_t V3_API one(void*) { return 1; }
static v3_param_id V3_API qId(void*) { return tuningId; }
static int32_t V3_API qCount(void*) { return 1; }
static v3_result V3_API qPoint(void*, int32_t, int32_t* off, double* v) { *off = 0; *v = 10. / 14; return V3_OK; }
static v3_result V3_API qAdd(void*, int32_t, double, int32_t*) { return V3_NOT_IMPLEMENTED; }
static v3_param_value_queue_cpp queueT, *queueP = &queueT;
static int32_t V3_API cCount(void*) { return sendTuning; }
static v3_param_value_queue** V3_API cGet(void*, int32_t) { return (v3_param_value_queue**)&queueP; }
static v3_param_value_queue** V3_API cAdd(void*, const v3_param_id*, int32_t*) { return nullptr; }
static v3_param_changes_cpp changesT, *changesP = &changesT;

#define NEED(x) if (!(x)) { printf("FAILED: %s\n", #x); return 1; }
int main(int, char** a) {
    queueT.query_interface = changesT.query_interface = qi; queueT.ref = queueT.unref = changesT.ref = changesT.unref = one;
    queueT.queue = {qId, qCount, qPoint, qAdd}; changesT.changes = {cCount, cGet, cAdd};
    HMODULE lib = LoadLibraryA(a[1]); NEED(lib);
    if (auto init = (bool (*)())GetProcAddress(lib, "InitDll")) NEED(init());
    auto get = (v3_plugin_factory** (V3_API*)())GetProcAddress(lib, "GetPluginFactory"); NEED(get);
    v3_plugin_factory** f = get(); NEED(f);
    v3_class_info info; NEED(v3_cpp_obj(f)->get_class_info(f, 0, &info) == V3_OK);
    printf("loaded: %s\n", info.name);
    v3_component** c = nullptr; NEED(v3_cpp_obj(f)->create_instance(f, info.class_id, v3_component_iid, (void**)&c) == V3_OK);
    NEED(v3_cpp_obj_initialize(c, nullptr) == V3_OK);
    v3_edit_controller** e = nullptr; v3_tuid ctl; bool separate = false;
    if (v3_cpp_obj_query_interface(c, v3_edit_controller_iid, &e) != V3_OK) {
        NEED(v3_cpp_obj(c)->get_controller_class_id(c, ctl) == V3_OK);
        NEED(v3_cpp_obj(f)->create_instance(f, ctl, v3_edit_controller_iid, (void**)&e) == V3_OK);
        NEED(v3_cpp_obj_initialize(e, nullptr) == V3_OK); separate = true;
    }
    bool found = false;
    for (int i = 0; i < v3_cpp_obj(e)->get_parameter_count(e); i++) {
        v3_param_info p; v3_cpp_obj(e)->get_parameter_info(e, i, &p); char n[64] = {0};
        for (int k = 0; k < 63; k++) n[k] = (char)p.title[k];
        if (!strcmp(n, "Tuning")) { tuningId = p.param_id; found = true; }
    }
    NEED(found);
    v3_str_128 text; NEED(v3_cpp_obj(e)->get_parameter_string_for_value(e, tuningId, 10. / 14, text) == V3_OK);
    printf("tuning: "); for (int k = 0; text[k]; k++) putchar((char)text[k]); puts("");
    v3_audio_processor** p = nullptr; NEED(v3_cpp_obj_query_interface(c, v3_audio_processor_iid, &p) == V3_OK);
    v3_process_setup setup = {V3_REALTIME, V3_SAMPLE_32, 64, 48000}; NEED(v3_cpp_obj(p)->setup_processing(p, &setup) == V3_OK);
    v3_cpp_obj(c)->activate_bus(c, V3_AUDIO, V3_INPUT, 0, true); v3_cpp_obj(c)->activate_bus(c, V3_AUDIO, V3_OUTPUT, 0, true);
    NEED(v3_cpp_obj(c)->set_active(c, true) == V3_OK); v3_cpp_obj(p)->set_processing(p, true);
    FILE* in = fopen(a[2], "rb"); FILE* out = fopen(a[3], "wb"); NEED(in && out);
    float x[64], l[64], r[64]; float* ins[2] = {x, x}; float* outs[2] = {l, r};
    while (fread(x, 4, 64, in) == 64) {
        v3_audio_bus_buffers bi = {}, bo = {}; bi.num_channels = bo.num_channels = 2; bi.channel_buffers_32 = ins; bo.channel_buffers_32 = outs;
        v3_process_data d = {}; d.process_mode = V3_REALTIME; d.symbolic_sample_size = V3_SAMPLE_32; d.nframes = 64;
        d.num_input_buses = d.num_output_buses = 1; d.inputs = &bi; d.outputs = &bo; d.input_params = d.output_params = (v3_param_changes**)&changesP;
        NEED(v3_cpp_obj(p)->process(p, &d) == V3_OK); sendTuning = false; fwrite(l, 4, 64, out);
    }
    fclose(out); v3_cpp_obj(p)->set_processing(p, false); v3_cpp_obj(c)->set_active(c, false);
    v3_cpp_obj_unref(p); if (separate) v3_cpp_obj_terminate(e);
    v3_cpp_obj_unref(e); v3_cpp_obj_terminate(c); v3_cpp_obj_unref(c); v3_cpp_obj_unref(f);
    if (auto done = (bool (*)())GetProcAddress(lib, "ExitDll")) done();
    FreeLibrary(lib); puts("unloaded cleanly"); return 0;
}
