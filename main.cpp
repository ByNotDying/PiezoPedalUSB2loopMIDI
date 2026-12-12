#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <mmsystem.h>
#include <wrl/client.h>
#include <propsys.h>
#include <conio.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include "velocity.hpp"

using Microsoft::WRL::ComPtr;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
std::atomic<bool> stopping{false};
BOOL WINAPI ctrl_handler(DWORD type) {
    if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT) {
        stopping.store(true); return TRUE;
    }
    return FALSE;
}
void check(HRESULT hr, const char* where) {
    if (FAILED(hr)) {
        std::ostringstream s;
        s << where << " failed (HRESULT 0x" << std::hex << uint32_t(hr) << ')';
        throw std::runtime_error(s.str());
    }
}
struct ComSession {
    ComSession() { check(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "CoInitializeEx"); }
    ~ComSession() { CoUninitialize(); }
};
struct Event {
    HANDLE handle = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    Event() { if (!handle) throw std::runtime_error("CreateEvent failed"); }
    ~Event() { CloseHandle(handle); }
};
struct Realtime {
    DWORD index = 0;
    HANDLE task = AvSetMmThreadCharacteristicsW(L"Pro Audio", &index);
    ~Realtime() { if (task) AvRevertMmThreadCharacteristics(task); }
};
struct FormatFree { void operator()(WAVEFORMATEX* p) const { CoTaskMemFree(p); } };
using FormatPtr = std::unique_ptr<WAVEFORMATEX, FormatFree>;

// PKEY_Device_FriendlyName; kept local to avoid additional GUID dependencies.
constexpr PROPERTYKEY friendly_key = {{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};
std::wstring friendly(IMMDevice* dev) {
    ComPtr<IPropertyStore> store;
    if (FAILED(dev->OpenPropertyStore(STGM_READ, store.GetAddressOf()))) return L"Unknown input";
    PROPVARIANT p{};
    std::wstring name = L"Unknown input";
    if (SUCCEEDED(store->GetValue(friendly_key, &p)) && p.vt == VT_LPWSTR && p.pwszVal)
        name = p.pwszVal;
    PropVariantClear(&p);
    return name;
}
int read_int(const wchar_t* prompt, int lo, int hi, int def) {
    for (;;) {
        std::wcout << prompt << L" [" << def << L"]: " << std::flush;
        std::wstring line;
        if (!std::getline(std::wcin, line)) throw std::runtime_error("Input closed");
        if (line.empty()) return def;
        try { size_t n=0; int i=std::stoi(line,&n); if(n==line.size() && i>=lo && i<=hi) return i; } catch (...) {}
        std::wcout << L"Enter a number from " << lo << L" to " << hi << L".\n";
    }
}

struct Midi {
    HMIDIOUT handle = nullptr;
    unsigned note = 36, channel = 9;
    bool pending = false;
    Clock::time_point due{};
    std::atomic<unsigned>& errors;
    explicit Midi(std::atomic<unsigned>& err) : errors(err) {}
    void open(unsigned id) {
        MMRESULT r = midiOutOpen(&handle, id, 0, 0, CALLBACK_NULL);
        if(r != MMSYSERR_NOERROR) { handle = nullptr; throw std::runtime_error("Could not open MIDI output; check loopMIDI is running and select its port."); }
    }
    void send(unsigned status, unsigned vel) {
        if(handle && midiOutShortMsg(handle, DWORD(status | channel | (note << 8) | (vel << 16))) != MMSYSERR_NOERROR)
            ++errors;
    }
    void off() { if(pending) { send(0x80,0); pending=false; } }
    void hit(unsigned velocity) {
        if(!handle) return;
        off(); send(0x90,velocity); pending=true; due=Clock::now()+12ms;
    }
    void tick() { if(pending && Clock::now() >= due) off(); }
    ~Midi() { if(handle) { off(); midiOutReset(handle); midiOutClose(handle); } }
};

struct Decoder {
    enum Kind { F32, I16, I24, I32, U8 } kind;
    unsigned bytes, channels, align;
    explicit Decoder(const WAVEFORMATEX& f) : bytes(f.wBitsPerSample/8), channels(f.nChannels), align(f.nBlockAlign) {
        unsigned tag=f.wFormatTag;
        if(tag==WAVE_FORMAT_EXTENSIBLE && f.cbSize>=22) {
            const auto& x = reinterpret_cast<const WAVEFORMATEXTENSIBLE&>(f);
            // PCM and IEEE float KS subtypes share this standard GUID tail.
            const GUID& g=x.SubFormat;
            constexpr unsigned char tail[8]={0x80,0,0,0xaa,0,0x38,0x9b,0x71};
            if(g.Data2!=0 || g.Data3!=0x0010 || std::memcmp(g.Data4,tail,8)!=0)
                throw std::runtime_error("Unsupported extended audio format");
            tag=g.Data1;
        }
        if(tag==WAVE_FORMAT_IEEE_FLOAT && f.wBitsPerSample==32) kind=F32;
        else if(tag==WAVE_FORMAT_PCM && f.wBitsPerSample==16) kind=I16;
        else if(tag==WAVE_FORMAT_PCM && f.wBitsPerSample==24) kind=I24;
        else if(tag==WAVE_FORMAT_PCM && f.wBitsPerSample==32) kind=I32;
        else if(tag==WAVE_FORMAT_PCM && f.wBitsPerSample==8) kind=U8;
        else throw std::runtime_error("Unsupported audio sample format");
        if(!channels || !bytes || align<channels*bytes) throw std::runtime_error("Invalid audio format");
    }
    float read(const BYTE* p) const {
        switch(kind) {
        case F32: { float v; std::memcpy(&v,p,4); return std::isfinite(v)?v:0.f; }
        case I16: { int16_t v; std::memcpy(&v,p,2); return v/32768.f; }
        case I24: { int32_t v=int32_t(p[0])|(int32_t(p[1])<<8)|(int32_t(p[2])<<16); if(v&0x800000) v-=0x1000000; return v/8388608.f; }
        case I32: { int32_t v; std::memcpy(&v,p,4); return float(double(v)/2147483648.0); }
        case U8: return (int(p[0])-128)/128.f;
        }
        return 0;
    }
};

struct Stats {
    std::atomic<float> peak{0};
    std::atomic<uint64_t> hits{0}, glitches{0}, clips{0};
    std::atomic<unsigned> midi_errors{0};
    std::atomic<int> db{-40};
    std::atomic<unsigned> cooldown{30};
    std::atomic<int> full_db{-12};
    std::atomic<unsigned> last_velocity{0};
    std::atomic<float> last_peak{0};
    VelocityConfig velocity; // set before monitor starts; otherwise immutable
};
void update_peak(std::atomic<float>& target,float value) {
    float old=target.load(std::memory_order_relaxed);
    while(value>old && !target.compare_exchange_weak(old,value,std::memory_order_relaxed)) {}
}
void monitor(std::stop_token token, Stats& s) {
    while(!token.stop_requested() && !stopping.load()) {
        while(_kbhit()) {
            int ch=_getch();
            if(ch==0 || ch==224) { (void)_getch(); continue; }
            if(ch=='q'||ch=='Q'||ch==27) stopping.store(true);
            if(ch=='-'||ch=='_') s.db.store(std::max(-90,s.db.load()-3));
            if(ch=='+'||ch=='=') s.db.store(std::min(-3,s.db.load()+3));
            if(ch=='[') s.cooldown.store(std::max(5,int(s.cooldown.load())-5));
            if(ch==']') s.cooldown.store(std::min(200u,s.cooldown.load()+5));
            if(ch==',' || ch=='<') s.full_db.store(std::max(-87,s.full_db.load()-3));
            if(ch=='.' || ch=='>') s.full_db.store(std::min(0,s.full_db.load()+3));
            if(ch=='r'||ch=='R') { s.hits.store(0); s.glitches.store(0); s.clips.store(0); s.midi_errors.store(0); s.last_velocity.store(0); s.last_peak.store(0); }
        }
        float peak=s.peak.exchange(0);
        float db=20*std::log10(std::max(peak,0.000001f));
        std::wcout << L"\rPeak " << std::fixed << std::setprecision(1) << std::setw(6) << db << L" dB | th " << std::setw(3) << s.db.load()
            << L" | gap " << std::setw(3) << s.cooldown.load() << L"ms | hits " << std::setw(6) << s.hits.load()
            << L" | vel " << std::setw(3) << s.last_velocity.load()
            << L" | hit dB " << std::setw(6) << amplitude_db(s.last_peak.load());
        if(s.velocity.window_ms) std::wcout << L" | full " << std::setw(3) << int(effective_full_db(float(s.db.load()), float(s.full_db.load())));
        else std::wcout << L" | fixed";
        std::wcout << L" | G " << s.glitches.load() << L" C " << s.clips.load() << L" E " << s.midi_errors.load() << L"     " << std::flush;
        std::this_thread::sleep_for(100ms);
    }
}

int main() {
    try {
        ComSession com;
        SetConsoleCtrlHandler(ctrl_handler,TRUE);
        std::wcout << L"KU100 Audio-to-MIDI v0.2 (Windows 10/11)\n\nAudio capture devices:\n";
        ComPtr<IMMDeviceEnumerator> en;
        check(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(en.GetAddressOf())),"Create device enumerator");
        ComPtr<IMMDeviceCollection> list;
        check(en->EnumAudioEndpoints(eCapture,DEVICE_STATE_ACTIVE,list.GetAddressOf()),"List capture devices");
        UINT n=0; check(list->GetCount(&n),"Get device count");
        if(!n) throw std::runtime_error("No enabled recording devices found");
        for(UINT i=0;i<n;++i) { ComPtr<IMMDevice> d; check(list->Item(i,d.GetAddressOf()),"Get device"); std::wcout << i << L": " << friendly(d.Get()) << L'\n'; }
        int chosen=read_int(L"Audio input number",0,int(n)-1,0);
        ComPtr<IMMDevice> dev; check(list->Item(chosen,dev.GetAddressOf()),"Select input");
        std::wcout << L"\nMIDI outputs (select loopMIDI, or -1 to test audio only):\n-1: Diagnostic only\n";
        UINT m=midiOutGetNumDevs();
        for(UINT i=0;i<m;++i) { MIDIOUTCAPSW c{}; if(midiOutGetDevCapsW(i,&c,sizeof(c))==MMSYSERR_NOERROR) std::wcout << i << L": " << c.szPname << L'\n'; }
        int midi_id=read_int(L"MIDI output number",-1,int(m)-1,-1);
        Stats stats;
        Midi midi(stats.midi_errors);
        if(midi_id>=0) {
            midi.note=read_int(L"MIDI note (36 = bass drum)",0,127,36);
            midi.channel=read_int(L"MIDI channel",1,16,10)-1;
        }
        stats.velocity.window_ms=read_int(L"Peak window (ms; 0 = fixed velocity)",0,5,3);
        if(stats.velocity.window_ms) {
            stats.velocity.minimum=read_int(L"Minimum velocity",1,127,15);
            stats.full_db.store(read_int(L"Full velocity peak (dBFS)",-87,0,-12));
        } else {
            stats.velocity.fixed=read_int(L"Fixed velocity",1,127,110);
        }
        if(midi_id>=0) midi.open(midi_id);
        ComPtr<IAudioClient> audio;
        check(dev->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(audio.GetAddressOf())),"Activate audio client");
        WAVEFORMATEX* raw=nullptr; check(audio->GetMixFormat(&raw),"Get mix format"); FormatPtr fmt(raw);
        Decoder decoder(*fmt);
        Event event;
        HRESULT low_result=E_NOINTERFACE;
        UINT32 period=0, def=0, fundamental=0, maximum=0;
        ComPtr<IAudioClient3> low;
        if(SUCCEEDED(audio.As(&low))) {
            low_result=low->GetSharedModeEnginePeriod(fmt.get(),&def,&fundamental,&period,&maximum);
            if(SUCCEEDED(low_result)) low_result=low->InitializeSharedAudioStream(AUDCLNT_STREAMFLAGS_EVENTCALLBACK,period,fmt.get(),nullptr);
        }
        if(FAILED(low_result)) {
            low.Reset(); audio.Reset();
            check(dev->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(audio.GetAddressOf())),"Activate fallback audio client");
            check(audio->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_EVENTCALLBACK,200000,0,fmt.get(),nullptr),"Initialize shared capture");
            std::wcout << L"Using standard shared WASAPI (minimum-period request unavailable).\n";
        } else {
            std::wcout << L"Requested low-latency shared engine period: " << 1000.0*period/fmt->nSamplesPerSec << L" ms.\n";
        }
        check(audio->SetEventHandle(event.handle),"Set capture event");
        ComPtr<IAudioCaptureClient> capture;
        check(audio->GetService(IID_PPV_ARGS(capture.GetAddressOf())),"Get capture service");
        UINT32 buffer=0; check(audio->GetBufferSize(&buffer),"Get buffer size");
        std::wcout << L"Input: " << friendly(dev.Get()) << L" | " << fmt->nSamplesPerSec << L" Hz | " << decoder.channels << L" channels | endpoint buffer " << buffer << L" frames\n";
        std::wcout << L"Keys: - more sensitive, + less sensitive, [ shorter gap, ] longer gap, R reset counters, Q quit.\n";
        if(stats.velocity.window_ms) std::wcout << L", louder velocity / . quieter velocity (adjust full-velocity peak).\n";
        std::wcout << L"Keep the pedal still at first, then tap normally. Peak meter updates every 100 ms. G = glitches, C = clips, E = MIDI errors.\n";
        VelocityTrigger detector(fmt->nSamplesPerSec);
        // 20 Hz high-pass rejects DC bias and slow drift. Use max magnitude across channels.
        float a=std::exp(-2.f*3.14159265f*20.f/fmt->nSamplesPerSec);
        std::vector<float> previous(decoder.channels,0), filtered(decoder.channels,0);
        bool initialized=false;
        check(audio->Start(),"Start audio capture");
        std::jthread ui(monitor,std::ref(stats));
        Realtime rt;
        while(!stopping.load()) {
            DWORD wait=WaitForSingleObject(event.handle,5);
            if(wait==WAIT_FAILED) throw std::runtime_error("Audio event wait failed");
            midi.tick();
            if(wait!=WAIT_OBJECT_0) continue;
            UINT32 packet=0; check(capture->GetNextPacketSize(&packet),"Get packet size");
            while(packet && !stopping.load()) {
                BYTE* data=nullptr; UINT32 frames=0; DWORD flags=0;
                check(capture->GetBuffer(&data,&frames,&flags,nullptr,nullptr),"Read audio buffer");
                if(flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) { ++stats.glitches; detector.discontinuity(); initialized=false; }
                bool silent=(flags&AUDCLNT_BUFFERFLAGS_SILENT)!=0;
                float threshold=std::pow(10.f,float(stats.db.load())/20.f), peak=0;
                unsigned gap=stats.cooldown.load();
                VelocityConfig velocity=stats.velocity;
                velocity.full_db=float(stats.full_db.load());
                uint64_t clips=0;
                for(UINT32 frame=0;frame<frames;++frame) {
                    float magnitude=0, raw_peak=0;
                    for(unsigned ch=0;ch<decoder.channels;++ch) {
                        float x=silent?0.f:decoder.read(data+size_t(frame)*decoder.align+ch*decoder.bytes);
                        if(!initialized) { previous[ch]=x; filtered[ch]=0; }
                        float y=a*(filtered[ch]+x-previous[ch]); previous[ch]=x; filtered[ch]=y;
                        magnitude=std::max(magnitude,std::abs(y)); raw_peak=std::max(raw_peak,std::abs(x));
                    }
                    initialized=true;
                    peak=std::max(peak,magnitude); if(raw_peak>=0.999f) ++clips;
                    const Hit hit=detector.sample(magnitude,threshold,gap,velocity);
                    if(hit.velocity) {
                        midi.hit(hit.velocity);
                        stats.last_peak.store(hit.peak);
                        stats.last_velocity.store(hit.velocity);
                        ++stats.hits;
                    }
                }
                update_peak(stats.peak,peak); if(clips) stats.clips.fetch_add(clips);
                check(capture->ReleaseBuffer(frames),"Release audio buffer");
                midi.tick();
                check(capture->GetNextPacketSize(&packet),"Get next packet size");
            }
        }
        audio->Stop(); midi.off(); ui.request_stop(); ui.join();
        std::wcout << L"\nStopped. Total hits: " << stats.hits.load() << L'\n';
        return 0;
    } catch(const std::exception& e) { std::cerr << "\nError: " << e.what() << '\n'; return 1; }
}
