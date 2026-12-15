#include "MidiInput.h"
#include "AudioAnalysisEngine.h"
#include "MidiGenerationEngine.h"
#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"
#include <iostream>
#include <functional>
#include <iomanip>
#include <sstream>
#include <unordered_set>
#include <chrono>
#include <cstdint>
#include <tuple>

namespace fs = std::filesystem;
namespace dataset {
constexpr int rate = 22050;
struct Cancelled {};
void check(const std::atomic<bool>& cancel) {
    if (cancel.load()) throw Cancelled{};
}
std::string json(const std::string &s) {
    std::ostringstream out;
    out << '"';
    for (unsigned char c : s) {
        if (c=='"' || c=='\\') out << '\\' << c;
        else if (c<32) out << "\\u00" << std::hex << std::setw(2) << std::setfill('0') << int(c);
        else out << c;
    }
    return out.str()+'"';
}
std::ofstream output(const fs::path& path) {
    std::ofstream f;
    f.exceptions(std::ios::badbit|std::ios::failbit);
    f.open(path,std::ios::binary);
    f << std::setprecision(12);
    return f;
}
struct Reader {
    drwav wav{};
    explicit Reader(const fs::path &path) {
#ifdef _WIN32
        auto ok = drwav_init_file_w(&wav,path.c_str(),nullptr);
#else
        auto ok = drwav_init_file(&wav,path.c_str(),nullptr);
#endif
        if (!ok) throw std::runtime_error("Invalid WAV");
    }
    ~Reader(){drwav_uninit(&wav);}
};
struct Stats {
    uint64_t wav=0,midi=0,pairs=0,duplicates=0,errors=0,silent=0,fullScale=0,notes=0;
    uint64_t tp=0,fp=0,fn=0,evaluated=0;
    double seconds=0;
};
std::string scanWav(const fs::path& path, Stats& stats, std::atomic<bool>& cancel) {
    Reader reader(path);
    auto &w=reader.wav;
    if (!w.channels || w.channels>64 || !w.sampleRate || !w.totalPCMFrameCount)
        throw std::runtime_error("Empty or unsupported WAV");
    std::vector<float> buf(4096*w.channels);
    uint64_t frames=0;
    double peak=0,power=0;
    while (auto n=drwav_read_pcm_frames_f32(&w,4096,buf.data())) {
        check(cancel);
        for (size_t i=0;i<n*w.channels;++i) {
            double x=buf[i];
            if (!std::isfinite(x)) throw std::runtime_error("Non-finite WAV sample");
            power+=x*x;
            peak=std::max(peak,std::abs(x));
        }
        frames+=n;
    }
    if (frames!=w.totalPCMFrameCount) throw std::runtime_error("Incomplete WAV");
    double sec=double(frames)/w.sampleRate;
    ++stats.wav; stats.seconds+=sec;
    stats.silent+=peak<.00001; stats.fullScale+=peak>=.9999;
    std::ostringstream line;
    line<<std::setprecision(12)<<",\"seconds\":"<<sec<<",\"rate\":"<<w.sampleRate
        <<",\"channels\":"<<w.channels<<",\"peak\":"<<peak<<",\"rms\":"<<sqrt(power/frames/w.channels);
    return line.str();
}
// Group variants and velocity-only edits of the same timed score.
std::string scoreId(Song &song) {
    std::sort(song.notes.begin(),song.notes.end(),[](auto a,auto b){
        return std::tie(a.start,a.pitch,a.end,a.velocity)<std::tie(b.start,b.pitch,b.end,b.velocity);
    });
    uint64_t h=14695981039346656037ULL;
    for (auto n:song.notes) {
        for(auto v:{std::llround(n.start*rate),std::llround(n.end*rate),(long long)n.pitch}) {
            h^=uint64_t(v); h*=1099511628211ULL;
        }
    }
    std::ostringstream key;
    key<<std::hex<<std::setw(16)<<std::setfill('0')<<h;
    return key.str();
}
// Stream a mono PCM file in fixed-size blocks. The reference uses the same
// rounded sample boundaries as the oscillator, including leading rests.
void synth(const Song &s,int timbre,const fs::path &path,std::atomic<bool>& cancel,Audio *audio) {
    const int frames=int(std::llround(s.length*rate));
    auto out=output(path);
    auto putLE=[&](uint32_t x,int count){while(count--){out.put(char(x&255)); x>>=8;}};
    out<<"RIFF";putLE(36+frames*2,4);out<<"WAVEfmt ";putLE(16,4);
    putLE(1,2);putLE(1,2);putLE(rate,4);putLE(rate*2,4);putLE(2,2);putLE(16,2);
    out<<"data"; putLE(frames*2,4);
    if(audio){audio->rate=rate;audio->stereo.resize(size_t(frames)*2);}
    struct Voice {int a,b; double omega,gain;};
    std::vector<Voice> active;
    size_t i=0;
    for(int base=0;base<frames;base+=4096) {
        check(cancel);
        const int stop=std::min(base+4096,frames);
        double mix[4096]{};
        while(i<s.notes.size() && std::llround(s.notes[i].start*rate)<stop) {
            auto n=s.notes[i++];
            active.push_back({int(std::llround(n.start*rate)),int(std::llround(n.end*rate)),
                2*dsp::pi*440*std::exp2((n.pitch-69)/12.)/rate,n.velocity/127.});
        }
        if(active.size()>4096) throw std::runtime_error("Too many concurrent events");
        for(auto v:active) {
            if(v.omega>=dsp::pi) throw std::runtime_error("Pitch above Nyquist");
            for(int j=std::max(base,v.a);j<std::min(stop,v.b);++j) {
                double t=(j-v.a)/double(rate), x=(j-v.a)*v.omega;
                double env=std::min({1.,t*250.,(v.b-j)/(.009*rate)});
                double y=sin(x);
                if (timbre && 2*v.omega<dsp::pi) y+=.35*sin(2*x);
                if (timbre==2 && 3*v.omega<dsp::pi) y+=.26*sin(3*x);
                if(timbre==1) env*=.12+.88*exp(-4*t);
                mix[j-base]+=y*env*v.gain;
            }
        }
        active.erase(std::remove_if(active.begin(),active.end(),[&](auto v){return v.b<=stop;}),active.end());
        for(int j=base;j<stop;++j) {
            int pcm=int(std::lround(32767*std::tanh(.22*mix[j-base])));
            putLE(uint16_t(pcm),2);
            if(audio) audio->stereo[j*2]=audio->stereo[j*2+1]=pcm/32768.f;
        }
    }
    out.close();
}
// Compare pitch-class sets at the centre of each 80 ms frame. No chord
// labels or accuracy claims for unrelated real recordings.
void evaluate(const Audio &a,const Song &s,Stats &stats,std::atomic<bool>& cancel) {
    auto p=dsp::analyse(a,true,cancel);
    check(cancel);
    const auto blocks=render(p);
    size_t i=0,k=0;
    std::vector<Note> held;
    for(double t=.04;t<s.length;t+=.08) {
        while(i<s.notes.size() && s.notes[i].start<=t) held.push_back(s.notes[i++]);
        held.erase(std::remove_if(held.begin(),held.end(),[&](auto n){return n.end<=t;}),held.end());
        while(k<blocks.size() && blocks[k].end<=t) ++k;
        bool truth[12]{},guess[12]{};
        for(auto n:held) truth[n.pitch%12]=true;
        if(k<blocks.size() && blocks[k].start<=t) for(int n:blocks[k].notes)guess[n%12]=true;
        for(int j=0;j<12;j++){
            stats.tp+=truth[j]&&guess[j];stats.fp+=!truth[j]&&guess[j];stats.fn+=truth[j]&&!guess[j];
        }
    }
    ++stats.evaluated;
}
// At 120 BPM and 11025 PPQ one MIDI tick equals one audio sample.
void reference(const Song &s,const fs::path& dir) {
    auto csv=output(dir/"notes.csv");
    csv<<"start_sample,end_sample,pitch,velocity\n";
    struct Edge { unsigned tick; int key,vel; };
    std::vector<Edge> edges;
    for (auto n:s.notes) {
        auto a=unsigned(std::llround(n.start*rate)),b=unsigned(std::llround(n.end*rate));
        if (b<=a) throw std::runtime_error("Note shorter than one sample");
        edges.push_back({a,n.pitch,n.velocity});edges.push_back({b,n.pitch,0});
        csv<<a<<','<<b<<','<<n.pitch<<','<<n.velocity<<'\n';
    }
    csv.close();
    std::stable_sort(edges.begin(),edges.end(),[](auto a,auto b){
        return a.tick!=b.tick ? a.tick<b.tick : (!a.vel && b.vel);
    });
    Bytes track{0,255,81,3,7,161,32};
    unsigned last=0;
    for (auto e:edges) {
        delta(track,e.tick-last); last=e.tick;
        track.push_back(e.vel?144:128);track.push_back(e.key);track.push_back(e.vel);
    }
    delta(track,unsigned(std::llround(s.length*rate))-last);
    track.insert(track.end(),{255,47,0});
    Bytes bytes{'M','T','h','d',0,0,0,6,0,0,0,1};
    put(bytes,rate/2,2);
    bytes.insert(bytes.end(),{'M','T','r','k'});put(bytes,unsigned(track.size()),4);
    bytes.insert(bytes.end(),track.begin(),track.end());
    if(!saveMidi(dir/"reference.mid",bytes))throw std::runtime_error("MIDI write failed");
}
using Log=std::function<void(std::wstring)>;
void summary(const fs::path& root,const Stats &s,bool stopped) {
    auto report=output(root/"resumen.json");
    report<<"{\n  \"version\": \"1.0.0\", \"cancelado\": "<<(stopped?"true":"false")
          <<",\n  \"wav\": "<<s.wav<<", \"segundos_wav\": "<<s.seconds<<", \"silenciosos\": "<<s.silent
          <<", \"pico_maximo\": "<<s.fullScale<<",\n  \"midi_unicos\": "<<s.midi
          <<", \"duplicados\": "<<s.duplicates<<", \"notas\": "<<s.notes
          <<",\n  \"pares\": "<<s.pairs<<", \"errores\": "<<s.errors
          <<", \"evaluados_dsp_high\": "<<s.evaluated<<",\n  \"tp\": "<<s.tp<<", \"fp\": "<<s.fp
          <<", \"fn\": "<<s.fn<<", \"f1_clases_de_altura\": ";
    auto den=2*s.tp+s.fp+s.fn;
    if(den) report<<2.*s.tp/den; else report<<"null";
    report<<"\n}\n";report.close();
}
int run(fs::path wav,fs::path midi,fs::path outputDir,int variants,bool eval,std::atomic<bool>& cancel,Log log) {
    if((wav.empty()&&midi.empty())||outputDir.empty()||variants<0||variants>3||
       (!wav.empty()&&!fs::is_directory(wav))||(!midi.empty()&&!fs::is_directory(midi))) {
        log(L"Revisa las carpetas seleccionadas.");return 1;
    }
    fs::create_directories(outputDir);
    auto root=outputDir/("CE-Dataset-"+std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count()));
    if(!fs::create_directory(root))throw std::runtime_error("Output busy");
    output(root/".ce-dataset").close();
    auto inventory=output(root/"inventario.jsonl");
    auto manifest=output(root/"pares.jsonl");
    Stats stats;
    std::unordered_set<std::string> seen;
    auto scan=[&](fs::path folder,bool isMidi){
        if(folder.empty())return;
        if(fs::exists(folder/".ce-dataset"))throw std::runtime_error("Generated input");
        for (fs::recursive_directory_iterator it(folder),end;it!=end;++it) {
            check(cancel);
            const auto &path=it->path();
            if(it->is_symlink()){it.disable_recursion_pending();continue;}
            if(it->is_directory()){
                if(fs::exists(path/".ce-dataset") || it.depth()>=64)it.disable_recursion_pending();
                continue;
            }
            if(!it->is_regular_file())continue;
            auto ext=path.extension().u8string();
            for(auto &c:ext) if(c>='A'&&c<='Z')c+='a'-'A';
            if(isMidi ? ext!=".mid" && ext!=".midi" : ext!=".wav")continue;
            auto progress=L"WAV "+std::to_wstring(stats.wav)+L"   MIDI "+std::to_wstring(stats.midi)+L"   Pares "+std::to_wstring(stats.pairs);
#ifdef _WIN32
            progress+=L"   "+path.filename().wstring();
#endif
            log(progress);
            const auto key=json(path.u8string());
            fs::path temp;
            try {
                if(!isMidi) {
                    auto info=scanWav(path,stats,cancel);
                    inventory<<"{\"file\":"<<key<<info<<"}\n";
                    continue;
                }
                auto song=readMidi(path);
                auto id=scoreId(song);
                if(!seen.insert(id).second) {
                    ++stats.duplicates;inventory<<"{\"file\":"<<key<<",\"duplicate\":"<<json(id)<<"}\n";continue;
                }
                ++stats.midi;stats.notes+=song.notes.size();
                const auto bucket=std::stoul(id.substr(0,4),nullptr,16)%10;
                std::string split=bucket==0?"test":bucket==1?"validation":"train";
                inventory<<"{\"file\":"<<key<<",\"score\":"<<json(id)<<",\"split\":"<<json(split)
                         <<",\"notes\":"<<song.notes.size()<<",\"seconds\":"<<song.length<<",\"initial_bpm\":"<<song.bpm<<"}\n";
                if(!variants)continue;
                const auto rel=fs::path(split)/id;
                if(fs::space(root).available<64000000ULL+uint64_t(variants*song.length*rate*2+song.notes.size()*70))
                    throw std::runtime_error("Insufficient disk space");
                auto staging=root/(id+".partial");
                if(!fs::create_directory(staging))throw std::runtime_error("Output conflict");
                temp=staging;
                reference(song,temp);
                Stats local;
                for(int v=0;v<variants;++v) {
                    Audio audio;
                    const bool measure=eval && song.length<=600 && song.length>=.5;
                    synth(song,v,temp/(std::to_string(v)+".wav"),cancel,measure?&audio:nullptr);
                    if(measure)evaluate(audio,song,local,cancel);
                }
                check(cancel);
                fs::create_directories(root/split);
                fs::rename(temp,root/rel);
                temp.clear();
                stats.pairs+=variants; stats.evaluated+=local.evaluated;
                stats.tp+=local.tp;stats.fp+=local.fp;stats.fn+=local.fn;
                for(int v=0;v<variants;++v)
                    manifest<<"{\"wav\":"<<json((rel/(std::to_string(v)+".wav")).generic_u8string())
                            <<",\"midi\":"<<json((rel/"reference.mid").generic_u8string())
                            <<",\"split\":"<<json(split)<<",\"score\":"<<json(id)<<"}\n";
            } catch (const std::exception &e) {
                ++stats.errors;
                inventory<<"{\"file\":"<<key<<",\"error\":"<<json(e.what())<<"}\n";
            } catch (Cancelled &) {
                if(!temp.empty())fs::remove_all(temp);
                throw;
            }
            if(!temp.empty())fs::remove_all(temp);
        }
    };
    bool stopped=false;
    try { scan(wav,false);scan(midi,true); } catch(Cancelled&){stopped=true;}
    inventory.close();manifest.close();summary(root,stats,stopped);
    log(std::wstring(L"WAV ")+std::to_wstring(stats.wav)+L"   MIDI "+std::to_wstring(stats.midi)+
        L"   Pares "+std::to_wstring(stats.pairs)+L"   Errores "+std::to_wstring(stats.errors));
    return stopped?2:stats.errors || (!stats.wav&&!stats.midi)?1:0;
}
} // namespace dataset

int runDataset(fs::path wav,fs::path midi,fs::path dir,int variants,bool eval,std::atomic<bool>& cancel,dataset::Log log){
    try { return dataset::run(wav,midi,dir,variants,eval,cancel,log); }
    catch (...) {log(L"Error de lectura o escritura. Comprueba permisos, espacio y rutas.");return 1;}
}
#ifdef _WIN32
#include "Window.h"
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR,int){
    int argc=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv)return 1;
    if(argc==1){LocalFree(argv);return launchWindow();}
    std::atomic<bool> cancel{false};
    int status=argc==6 && wcslen(argv[4])==1 && argv[4][0]>=L'0' && argv[4][0]<=L'3' &&
        (wcscmp(argv[5],L"0")==0 || wcscmp(argv[5],L"1")==0) ? runDataset(argv[1],argv[2],argv[3],_wtoi(argv[4]),_wtoi(argv[5])!=0,cancel,[](auto){}):1;
    LocalFree(argv);return status;
}
#else
int main(int argc,char **argv){
    std::atomic<bool> cancel{false};
    return argc==6?runDataset(argv[1],argv[2],argv[3],std::atoi(argv[4]),std::atoi(argv[5]),cancel,[](auto s){std::wcerr<<s<<L'\n';}):1;
}
#endif
