// dolby-c2-diag (ampliado): reproduce el crash de subscribed-indices EN PROCESO,
// sin HIDL, sin CCodec y sin cliente. Cada prueba corre en un hijo (fork) para
// poder ver la senal sin perder el resto de resultados.
//
// Uso:  ./dolby-c2-diag            -> corre todas las pruebas
//       ./dolby-c2-diag 4          -> solo la prueba 4
//
// Lanzar con el mismo LD_LIBRARY_PATH que el servicio, p. ej.:
//   LD_LIBRARY_PATH=/system/lib64:/vendor/lib64:/apex/com.android.i18n/lib64 ./dolby-c2-diag

#include <dlfcn.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include <C2Component.h>
#include <C2Config.h>

#include <codec2/hidl/1.0/ComponentStore.h>
#include <codec2/hidl/1.0/ComponentInterface.h>

using namespace android::hardware::media::c2::V1_0;
using namespace android::hardware::media::c2::V1_0::utils;
using android::sp;

#define COMP "c2.dolby.eac3.decoder"

using StorePtr = std::shared_ptr<C2ComponentStore>;
using IntfPtr = std::shared_ptr<C2ComponentInterface>;

// Mismo simbolo que el diag original: android::GetCodec2DolbyComponentStore()
static StorePtr loadStore() {
    void *h = dlopen("libcodec2_store_dolby.so", RTLD_NOW);
    if (!h) {
        printf("dlopen FAILED: %s\n", dlerror());
        return nullptr;
    }
    using Fn = StorePtr (*)();
    Fn fn = (Fn)dlsym(h, "_ZN7android28GetCodec2DolbyComponentStoreEv");
    if (!fn) {
        printf("dlsym FAILED: %s\n", dlerror());
        return nullptr;
    }
    StorePtr s = fn();
    printf("store=%p name=%s\n", (void *)s.get(), s ? s->getName().c_str() : "(null)");
    return s;
}

static IntfPtr makeIntf(const StorePtr &store) {
    IntfPtr intf;
    c2_status_t st = store->createInterface(COMP, &intf);
    printf("createInterface(%s) -> %d intf=%p\n", COMP, (int)st, (void *)intf.get());
    return intf;
}

// Prueba 0: que libs C2/stagefright hay realmente cargadas en el proceso
static int t0_maps() {
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return 1;
    char line[1024];
    std::string last;
    while (fgets(line, sizeof line, f)) {
        if (strstr(line, "codec2") || strstr(line, "stagefright") || strstr(line, "libbinder") ||
            strstr(line, "libui.so") || strstr(line, "libhidlbase") || strstr(line, "dolby") ||
            strstr(line, "ddpdec")) {
            const char *p = strchr(line, '/');
            std::string path = p ? p : line;
            if (path != last) printf("%s", path.c_str());
            last = path;
        }
    }
    fclose(f);
    return 0;
}

// Prueba 1: como describe el plugin el struct del param subscribed-indices
static int t1_describe() {
    StorePtr store = loadStore();
    if (!store) return 1;
    printf("CORE_INDEX esperado de C2SubscribedParamIndicesTuning = 0x%x\n",
           (unsigned)C2SubscribedParamIndicesTuning::CORE_INDEX);
    auto refl = store->getParamReflector();
    if (!refl) { printf("sin reflector\n"); return 1; }
    auto desc = refl->describe(C2Param::CoreIndex(C2SubscribedParamIndicesTuning::CORE_INDEX));
    if (!desc) {
        printf("describe(0x%x) -> null, probando core index sin flags (0x814)\n",
               (unsigned)C2SubscribedParamIndicesTuning::CORE_INDEX);
        desc = refl->describe(C2Param::CoreIndex(0x814u));
    }
    if (!desc) { printf("describe() -> null\n"); return 1; }
    printf("numFields=%zu\n", desc->numFields());
    for (const C2FieldDescriptor &fd : *desc) {
        printf("  campo name=%s type=0x%x extent=%zu\n", fd.name().c_str(),
               (unsigned)fd.type(), fd.extent());
    }
    printf("(para C2SimpleArrayStruct<uint32_t> se espera un unico campo 'values' UINT32 extent 0)\n");
    return 0;
}

// Prueba 2: lista de params soportados por el componente (esta 0x814?)
static int t2_supported() {
    StorePtr store = loadStore();
    if (!store) return 1;
    IntfPtr intf = makeIntf(store);
    if (!intf) return 1;
    std::vector<std::shared_ptr<C2ParamDescriptor>> v;
    c2_status_t st = intf->querySupportedParams_nb(&v);
    printf("querySupportedParams_nb -> %d (%zu params)\n", (int)st, v.size());
    for (auto &d : v) {
        uint32_t idx = (uint32_t)d->index();
        printf("  0x%08x %s%s\n", idx, d->name().c_str(),
               (idx & 0xFFFF) == (C2SubscribedParamIndicesTuning::CORE_INDEX & 0xFFFF)
                   ? "   <== subscribed-indices" : "");
    }
    return 0;
}

// Pruebas 3/4: config de subscribed-indices con 0 y con 1 elemento
static int tConfigValue(size_t n, uint32_t v) {
    StorePtr store = loadStore();
    if (!store) return 1;
    IntfPtr intf = makeIntf(store);
    if (!intf) return 1;
    auto p = C2SubscribedParamIndicesTuning::AllocUnique(n);
    for (size_t i = 0; i < n; i++) p->m.values[i] = v + (uint32_t)i;
    std::vector<std::unique_ptr<C2SettingResult>> failures;
    printf("config_vb con %zu elemento(s), valor=0x%08x...\n", n, v);
    c2_status_t st = intf->config_vb({p.get()}, C2_MAY_BLOCK, &failures);
    printf("config_vb -> %d, failures=%zu\n", (int)st, failures.size());
    return 0;
}

// Pruebas 10/11: config sobre la interfaz DEL COMPONENTE (camino real del wrapper HIDL)
static int tCompConfig(size_t n, uint32_t v) {
    StorePtr store = loadStore();
    if (!store) return 1;
    std::shared_ptr<C2Component> comp;
    c2_status_t st = store->createComponent(COMP, &comp);
    printf("createComponent(%s) -> %d comp=%p\n", COMP, (int)st, (void *)comp.get());
    if (!comp) return 1;
    auto intf = comp->intf();
    printf("comp->intf() = %p\n", (void *)intf.get());
    auto p = C2SubscribedParamIndicesTuning::AllocUnique(n);
    for (size_t i = 0; i < n; i++) p->m.values[i] = v + (uint32_t)i;
    std::vector<std::unique_ptr<C2SettingResult>> failures;
    printf("config_vb(component intf) con %zu elemento(s), valor=0x%08x...\n", n, v);
    st = intf->config_vb({p.get()}, C2_MAY_BLOCK, &failures);
    printf("config_vb -> %d, failures=%zu\n", (int)st, failures.size());
    return 0;
}

// Prueba 5: query del param (no pasa por el setter)
static int t5_query() {
    StorePtr store = loadStore();
    if (!store) return 1;
    IntfPtr intf = makeIntf(store);
    if (!intf) return 1;
    std::vector<std::unique_ptr<C2Param>> heap;
    c2_status_t st = intf->query_vb({}, {C2Param::Index((uint32_t)C2SubscribedParamIndicesTuning::PARAM_TYPE)},
                                    C2_MAY_BLOCK, &heap);
    printf("query_vb -> %d, devueltos=%zu\n", (int)st, heap.size());
    return 0;
}

// Pruebas 12/13: camino HIDL real. utils::ComponentStore -> IConfigurable::config
// con el param serializado (mismos bytes que manda el cliente).
static int tHidlConfig(size_t n, uint32_t v) {
    StorePtr store = loadStore();
    if (!store) return 1;
    auto hidlStore = new ComponentStore(store);
    printf("utils::ComponentStore status=%d\n", (int)hidlStore->status());
    sp<IComponentInterface> hIntf;
    hidlStore->createInterface(COMP, [&](Status st, const sp<IComponentInterface> &intf) {
        printf("hidl createInterface -> st=%d intf=%p\n", (int)st, intf.get());
        hIntf = intf;
    });
    if (!hIntf) { printf("sin interfaz HIDL\n"); return 1; }
    sp<IConfigurable> cfg = hIntf->getConfigurable();
    printf("getConfigurable -> %p\n", cfg.get());
    if (!cfg) return 1;
    auto p = C2SubscribedParamIndicesTuning::AllocUnique(n);
    for (size_t i = 0; i < n; i++) p->m.values[i] = v + (uint32_t)i;
    hidl_vec<uint8_t> blob;
    blob.resize(p->size());
    memcpy(blob.data(), p.get(), p->size());
    printf("config HIDL con blob de %zu bytes (n=%zu, valor=0x%08x)...\n",
           (size_t)blob.size(), n, v);
    cfg->config(blob, true, [&](Status st, const hidl_vec<SettingResult> &failures,
                                const hidl_vec<uint8_t> &out) {
        printf("hidl config -> st=%d failures=%zu out=%zu\n", (int)st, failures.size(),
               out.size());
    });
    return 0;
}

static int runTest(int t) {
    switch (t) {
        case 0: return t0_maps();
        case 1: return t1_describe();
        case 2: return t2_supported();
        case 3: return tConfigValue(0, 0);
        case 4: return tConfigValue(1, (uint32_t)C2SubscribedParamIndicesTuning::CORE_INDEX);
        case 6: return tConfigValue(1, 0xd2003000);  // raw.sample-rate
        case 7: return tConfigValue(1, 0xd2003001);  // raw.channel-count
        case 8: return tConfigValue(1, 0x9001080c);  // output.media-type
        case 9: return tConfigValue(1, 0x50010813);  // output.stream-count
        case 10: return tCompConfig(0, 0);
        case 11: return tCompConfig(1, 0xd2003000);
        case 12: return tHidlConfig(1, 0xd2003000);
        case 13: return tHidlConfig(0, 0);
        case 14: return tHidlConfig(2, 0xd2003000);
        case 15: return tHidlConfig(4, 0xd2003000);
        case 16: return tConfigValue(2, 0xd2003000);
        case 17: return tCompConfig(2, 0xd2003000);
        case 18: return tHidlConfig(1, 0x9001080c);  // output.media-type
        case 19: return tHidlConfig(1, 0x50010813);  // output.stream-count
        case 20: return tHidlConfig(1, 0x60000807);  // algo.time-stretch
        case 5: return t5_query();
    }
    return 2;
}

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    int first = 0, last = 20;
    if (argc > 1) first = last = atoi(argv[1]);
    for (int t = first; t <= last; t++) {
        printf("\n===== prueba %d =====\n", t);
        pid_t pid = fork();
        if (pid == 0) {
            int rc = runTest(t);
            _exit(rc);
        }
        int status = 0;
        waitpid(pid, &status, 0);
        if (WIFSIGNALED(status)) {
            printf("--> CRASH: senal %d (%s)\n", WTERMSIG(status), strsignal(WTERMSIG(status)));
        } else {
            printf("--> termino con codigo %d\n", WEXITSTATUS(status));
        }
    }
    return 0;
}
