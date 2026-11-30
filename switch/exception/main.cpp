// Asset-free diagnostic. Exercises reference SDK exception and memory units only.
// Intentional faults are confined to our own committed synthetic guest arena.
#include <switch.h>
#include <rex/exception_handler.h>
#include "guest_memory_switch.h"
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <thread>
#include <sys/stat.h>

namespace {
constexpr const char* dir = "sdmc:/switch/pdz_nx_exception/";
FILE* file = nullptr;
std::atomic<unsigned> writes{0};
std::atomic<unsigned> perf[64]{};
uint8_t* watch = nullptr;
static_assert(std::atomic<unsigned>::is_always_lock_free);
void log(const char* fmt, ...) {
    va_list a,b; va_start(a,fmt); va_copy(b,a);
    std::vprintf(fmt,a);
    if (file) { std::vfprintf(file,fmt,b); std::fflush(file); }
    va_end(b); va_end(a);
}
bool check(const char* name, bool value) {
    log("%s: %s (memory rc=%08x)\n",name,value?"PASS":"FAIL",unsigned(RexGmLastResult()));
    return value;
}
// Exact scalar instructions avoid compiler-dependent fault decode in this first test.
uint8_t load8(const void* p) {
    uint32_t value;
    asm volatile("ldrb %w0, [%1]" : "=r"(value) : "r"(p) : "memory");
    return uint8_t(value);
}
void store8(void* p, uint8_t v) {
    asm volatile("strb %w0, [%1]" : : "r"(uint32_t(v)), "r"(p) : "memory");
}
bool on_fault(rex::arch::Exception* ex, void*) {
    using E = rex::arch::Exception;
    if (ex->code()!=E::Code::kAccessViolation ||
        ex->access_violation_operation()!=E::AccessViolationOperation::kWrite ||
        ex->fault_address()!=reinterpret_cast<uintptr_t>(watch)) return false;
    writes.fetch_add(1,std::memory_order_relaxed);
    // Keep watch active; reference handler must emulate write through shadow.
    return true;
}
bool run() {
    auto* base=RexGmInit(0x120000000ULL);
    if (!check("RESERVATION",base!=nullptr)) return false;
    struct Cleanup { ~Cleanup(){ RexGmShutdown(); } } cleanup;
    constexpr size_t physical=0x100400000ULL, page=0x1000;
    constexpr size_t views[]={0x7f400000,0xa0400000,0xc0400000,0xe0400000,physical};
    bool registered=true;
    for (size_t off:views) registered &= RexGmAddView(base+off,physical,page);
    if (!check("VIEWS",registered)) return false;
    if (!check("COMMIT",RexGmCommit(physical,page,REX_GM_WRITE))) return false;
    if (!check("LAZY_INITIAL",RexGmMappedBytes()==0)) return false;
    auto* shadow=static_cast<uint8_t*>(RexGmShadowFor(reinterpret_cast<uintptr_t>(base+views[0])));
    if (!check("SHADOW",shadow!=nullptr)) return false;
    store8(shadow,0x51);
    watch=base+views[1];
    log("Installing handler; upstream 16-trial SIMD/FP state self-test follows (see stderr log).\n");
    rex::arch::ExceptionHandler::Install(on_fault,nullptr);
    struct Uninstall { ~Uninstall(){ rex::arch::ExceptionHandler::Uninstall(on_fault,nullptr); watch=nullptr; } } uninstall;
    if (!check("INSTALL_AND_REGISTER_SELFTEST_RETURNED",true)) return false;
    log("Testing automatic lazy fault-in (not explicit RexGmFaultIn).\n");
    size_t mapped=0;
    for(size_t off:views) {
        if (!check("FAULT_IN_CONTENT",load8(base+off)==0x51)) return false;
        mapped+=page;
        if (!check("FAULT_IN_ACCOUNTING",RexGmMappedBytes()==mapped)) return false;
    }
    if (!check("LAZY_FAULT_COUNTER",perf[18].load()>=5)) return false;
    if (!check("PROTECT_READ",RexGmProtect(watch,page,REX_GM_READ,nullptr))) return false;
    size_t len=page; RexGmAccess access=REX_GM_NONE;
    if (!check("LOGICAL_READ",RexGmQueryProtect(watch,&len,&access)&&access==REX_GM_READ)) return false;
    log("protection mode=%d (1=permission, 2=unmapping)\n",RexGmModoProteccion());
    if (!check("WATCHED_READ",load8(watch)==0x51 && writes.load()==0)) return false;
    log("Testing watched write.\n");
    store8(watch,0x61);
    if (!check("WATCHED_WRITE_CALLBACK",writes.load()==1)) return false;
    if (!check("SHADOW_WRITE",load8(shadow)==0x61)) return false;
    if (!check("OTHER_MIRROR_WRITE",load8(base+views[2])==0x61)) return false;
    len=page; access=REX_GM_NONE;
    if (!check("WATCH_STILL_ACTIVE",RexGmQueryProtect(watch,&len,&access)&&access==REX_GM_READ)) return false;
    std::atomic<unsigned> bad{0}, ready{0};
    std::atomic<bool> start{false};
    auto worker=[&] {
        ready.fetch_add(1);
        while(!start.load()) std::this_thread::yield();
        for(unsigned i=0;i<128;++i) if(load8(watch)!=0x61) ++bad;
    };
    log("Starting concurrent watched reads.\n");
    std::thread a(worker),b(worker);
    while(ready.load()!=2) std::this_thread::yield();
    start.store(true); a.join(); b.join();
    if (!check("CONCURRENT_READS",bad.load()==0&&writes.load()==1)) return false;
    if (!check("RESTORE_RW",RexGmProtect(watch,page,REX_GM_WRITE,nullptr))) return false;
    store8(watch,0x71);
    if (!check("RESTORED_WRITE",load8(shadow)==0x71&&writes.load()==1)) return false;
    log("fault counters: lazy=%u watched_read=%u emulated_write=%u\n",perf[18].load(),perf[1].load(),perf[3].load());
    if (!check("DECOMMIT",RexGmDecommit(physical,page))) return false;
    return check("EMPTY",RexGmCommittedBytes()==0&&RexGmMappedBytes()==0);
}
}
// Explicitly limited diagnostic adapters: no guest SEH, no external profiling backend.
extern "C" bool RexSwitchSehHandleFault(ThreadExceptionDump*) { return false; }
extern "C" const char* RexSwitchLogDir() { return dir; }
extern "C" void RexSwitchPerfCount(unsigned id) { if(id<64) perf[id].fetch_add(1,std::memory_order_relaxed); }
int main() {
    consoleInit(nullptr);
    mkdir(dir,0777);
    file=std::fopen("sdmc:/switch/pdz_nx_exception/probe.log","w");
    const bool stderr_ok=std::freopen("sdmc:/switch/pdz_nx_exception/exception-registers.log","w",stderr)!=nullptr;
    log("PerfectDarkZero-NX M1b | reference exception path\ncompiler=%s applet=%d\n",__VERSION__,int(appletGetAppletType()));
    log("Source: ReXGlue f5337cdc + Project8 3393f261 BSD patches 0003-0007 (selected units)\n");
    log("SD main log=%d register log=%d\n",int(file!=nullptr),int(stderr_ok));
    bool pass=false;
    if(file&&stderr_ok) pass=run();
    log("M1B_EXCEPTION_RESULT: %s\nNo game, GPU or full runtime linked.\nPress + to exit.\n",pass?"PASS":"FAIL");
    if(file){std::fclose(file);file=nullptr;}
    PadState pad{}; padConfigureInput(1,HidNpadStyleSet_NpadStandard); padInitializeDefault(&pad);
    while(appletMainLoop()){
        padUpdate(&pad);
        if(padGetButtonsDown(&pad)&HidNpadButton_Plus) break;
        consoleUpdate(nullptr);
    }
    consoleExit(nullptr);
    return pass?0:1;
}
