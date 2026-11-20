// Testy DSP jadra (Source/DSP.h) bez JUCE: LUFS meter na sinuse a limiter na sume.
// g++ -O2 -std=c++17 -ISource tests/DSPTests.cpp -o dsptest && ./dsptest
#include "DSP.h"
#include <cstdio>
#include <random>
int main(){
  for (double fs : {44100.0, 48000.0, 96000.0}) {
    mc::LoudnessMeter m; m.prepare(fs);
    float a = mc::dbToGain(-20.f);
    for (int i=0;i<(int)(fs*10);++i){ float s=a*std::sin(2*mc::kPi*997*i/fs); m.process(s,s);}
    printf("fs=%g  sine -20dBFS: M=%.2f S=%.2f I=%.2f (expect ~-20)\n",fs,m.getMomentary(),m.getShortTerm(),m.getIntegrated());
  }
  mc::LookaheadLimiter L; L.prepare(48000,2.0); L.set(-1.f,80.f);
  std::mt19937 rng(1); std::normal_distribution<float> nd(0,1);
  float mx=0;
  // test without final clamp influence: measure pre-clamp by setting active and checking
  for(int i=0;i<480000;++i){ float l=nd(rng)*1.5f*(i%20000<10000?1:0.2f), r=nd(rng); L.process(l,r,true); mx=std::max({mx,std::abs(l),std::abs(r)});}
  printf("limiter max out = %.4f dB (ceiling -1), latency=%d\n", mc::gainToDb(mx), L.getLatency());
}
