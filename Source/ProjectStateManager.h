#pragma once
#include "Model.h"
#include <iomanip>
#include <sstream>
inline std::string serialize(const Project &p, const std::filesystem::path &path, bool high,
                             int volume, int requestedMode = -1) {
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << std::setprecision(17) << "CE1 " << std::quoted(path.u8string()) << " " << high << " " << volume
      << " " << p.length << " " << p.bpm << " " << p.key << " " << p.meter << " " << p.offset << " "
      << p.velocity << " " << p.octave << " " << p.transpose << " " << p.grid << " " << p.invert << " "
      << p.lead << " " << p.simple << " " << p.bass << " " << p.sync << " " << p.from << " " << p.to
      << " " << p.chords.size() << "\n";
    for (auto &c : p.chords) {
        s << c.start << " " << c.end << " " << c.root << " " << c.type << " " << c.bass << " "
          << c.confidence << " " << c.custom.size();
        for (int n : c.custom)
            s << " " << n;
        s << "\n";
    }
    s << "Seconds " << p.lockSeconds << " " << p.neural << " " << p.hybrid << "\n";
    const auto &m=p.monitor;
    s<<"Monitor "<<m.level[0]<<" "<<m.level[1]<<" "<<m.level[2]<<" "<<m.mute<<" "<<m.solo
     <<" "<<m.blend<<" "<<m.shift<<" "<<m.loop<<" "<<m.begin<<" "<<m.end<<"\n";
    s<<"Tracks "<<m.level[3]<<" "<<p.includeHarmony<<" "<<p.includeMelody<<" "<<p.melody.size()<<"\n";
    for(auto n:p.melody)s<<n.start<<" "<<n.end<<" "<<n.pitch<<"\n";
    if (p.separateBass) {
        s << "BassLine " << p.bassLine.size() << "\n";
        for (auto n : p.bassLine) s << n.start << " " << n.end << " " << n.pitch << "\n";
    }
    if (requestedMode >= 0) s << "Mode " << requestedMode << "\n";
    return s.str();
}
inline bool restore(std::string text, Project &p, std::filesystem::path &path, bool &high, int &volume, int *requestedMode = nullptr) {
    std::istringstream s(text);
    s.imbue(std::locale::classic());
    std::string magic, file;
    size_t count;
    if (!(s >> magic >> std::quoted(file) >> high >> volume >> p.length >> p.bpm >> p.key >> p.meter >>
          p.offset >> p.velocity >> p.octave >> p.transpose >> p.grid >> p.invert >> p.lead >>
          p.simple >> p.bass >> p.sync >> p.from >> p.to >> count) ||
        magic != "CE1" || count > 100000 || volume < 0 || volume > 100 || p.length < 0 ||
        p.length > 86400 || p.key < -1 || p.key >= 24 || p.bpm < 0 || p.bpm > 999 || p.grid < 0 ||
        p.grid > 64 || p.octave < 1 || p.octave > 7 || abs(double(p.transpose)) > 48 || p.meter < 0 || p.meter > 32 || p.velocity < 1 ||
        p.velocity > 127 || p.from < 0 || p.to < 0 || p.to > p.length || p.from > p.length || (p.to > 0 && p.from >= p.to) ||
        p.offset < 0 || p.offset > std::max(2.,p.length))
        return false;
    path = std::filesystem::u8path(file);
    p.chords.clear();
    double prev = 0;
    for (size_t i = 0; i < count; i++) {
        ChordBlock c;
        size_t num;
        if (!(s >> c.start >> c.end >> c.root >> c.type >> c.bass >> c.confidence >> num) ||
            c.start < prev || c.end <= c.start || c.end > p.length + .0001 || num > 128 || c.root < -1 ||
            c.root > 11 || c.type < 0 || size_t(c.type) >= types.size() || c.bass < -1 || c.bass > 11)
            return false;
        c.custom.resize(num);
        for (int &n : c.custom)
            if (!(s >> n) || n < 0 || n > 127)
                return false;
        prev = c.end;
        p.chords.push_back(c);
    }
    p.lockSeconds = false; // legacy projects keep their original tempo policy
    std::string option;
    if (s >> option && option == "Seconds" && !(s >> p.lockSeconds))
        return false;
    p.neural = false;
    if (option == "Seconds" && s >> p.neural && p.neural)
        for (auto &c : p.chords)
            if (c.custom.empty()) return false;
    p.hybrid = false;
    if (option == "Seconds" && s >> p.hybrid && p.hybrid && p.neural) return false;
    p.monitor={};
    if(s >> option) {
        auto &m=p.monitor;
        if(option!="Monitor" || !(s>>m.level[0]>>m.level[1]>>m.level[2]>>m.mute>>m.solo
            >>m.blend>>m.shift>>m.loop>>m.begin>>m.end)) return false;
        for(int v:m.level) if(v<0 || v>100) return false;
        if(m.mute<0 || m.mute>15 || m.solo<0 || m.solo>15 || m.blend<0 || m.blend>100 ||
           m.shift < -500 || m.shift>500 || m.begin<0 || m.end>p.length ||
           (m.end!=0 && m.end-m.begin<.00999) || (m.end==0 && m.begin!=0)) return false;
    }
    p.melody.clear(); p.includeHarmony=true; p.includeMelody=false;
    if(s>>option){
        if(option!="Tracks" || !(s>>p.monitor.level[3]>>p.includeHarmony>>p.includeMelody>>count)
           || count>100000 || p.monitor.level[3]<0 || p.monitor.level[3]>100) return false;
        double last=0;
        for(size_t i=0;i<count;i++){
            LeadNote n;
            if(!(s>>n.start>>n.end>>n.pitch) || n.start<last || n.end<=n.start ||
                n.end>p.length || n.pitch<0 || n.pitch>127)return false;
            p.melody.push_back(n); last=n.end;
        }
    }
    p.separateBass = false;
    p.bassLine.clear();
    bool more = bool(s >> option);
    if (more && option == "BassLine") {
        if (!p.hybrid || !(s >> count) || count > 100000) return false;
        p.separateBass = true;
        double last = 0;
        for (size_t i = 0; i < count; ++i) {
            LeadNote n;
            if (!(s >> n.start >> n.end >> n.pitch) || n.start < last || n.end <= n.start ||
                n.end > p.length || n.pitch < 0 || n.pitch > 127) return false;
            p.bassLine.push_back(n);
            last = n.end;
        }
        more = bool(s >> option);
    }
    // Older projects only stored the backend that produced the notes.
    int mode = p.hybrid ? 3 : p.neural ? 2 : high ? 1 : 0;
    if (more && (option != "Mode" || !(s >> mode) || mode < 0 || mode > 3 || (s >> option)))
        return false;
    if (requestedMode) *requestedMode = mode;
    return true;
}
