#include "Session.h"
#include <iostream>
#include <chrono>
int main(int argc,char **argv){
    if(argc!=2) return 1;
    Session s;
    s.audio=loadAudio(argv[1],s.cancel);
    auto &p=s.p;
    p.length=s.audio->length();
    p.bass=true;
    for(double t=0;t+.25<=p.length;t+=.25){
        p.chords.push_back({t,t+.25,int(t*4)%12,6});
        p.melody.push_back({t,t+.25,72+int(t*4)%12});
    }
    s.publish();
    s.mode=3;
    float l[512],r[512],*buf[]={l,r};
    double checksum=0;
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<int(p.length*48000);i+=512){
        s.process(buf,2,512,48000);
        checksum+=l[250];
    }
    std::cout<<p.length<<" s, mix CPU wall ms "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<" checksum "<<checksum<<std::endl;
}
