// Offline testy pluginu MasterChain (bez DAW):
//  1) neutralne nastavenie -> plocha frekvencna odozva
//  2) syntetic. "song" + iteracia Match target -> ciel -14 LUFS, limiter drzi strop
//  3) render GUI do gui.png (v aktualnom adresari)
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <random>
#include <cstdio>

void setP(MasterChainAudioProcessor& p, const char* id, float v){ auto* q=p.getAPVTS().getParameter(id); q->setValueNotifyingHost(q->convertTo0to1(v)); }
int main(){
  juce::ScopedJuceInitialiser_GUI init;
  const double fs=48000; const int bs=512;
  // 1) neutral => flat magnitude
  { MasterChainAudioProcessor p; p.prepareToPlay(fs,bs);
    setP(p,"satOn",0); setP(p,"limOn",0); setP(p,"monoFreq",0);
    for (auto b:{"low","mid","high"}){ setP(p,(juce::String(b)+"Ratio").toRawUTF8(),1.0f);} 
    p.prepareToPlay(fs,bs);
    const int N=16384; juce::AudioBuffer<float> buf(2,N); buf.clear(); buf.setSample(0,0,1); buf.setSample(1,0,1);
    juce::MidiBuffer mb; for(int o=0;o<N;o+=bs){ juce::AudioBuffer<float> sub(buf.getArrayOfWritePointers(),2,o,std::min(bs,N-o)); p.processBlock(sub,mb);} 
    juce::dsp::FFT fft(14); std::vector<float> d(2*N,0); for(int i=0;i<N;++i) d[i]=buf.getSample(0,i);
    fft.performFrequencyOnlyForwardTransform(d.data());
    float mn=1e9,mx=-1e9; for(int k=10;k<N/2-200;++k){ float db=juce::Decibels::gainToDecibels(d[k]); mn=std::min(mn,db); mx=std::max(mx,db);} 
    printf("Neutral magnitude response: min %.3f dB, max %.3f dB, latency %d\n",mn,mx,p.getLatencySamples());
  }
  // 2) default settings + match target loop on synthetic "song"
  { MasterChainAudioProcessor p; p.prepareToPlay(fs,bs);
    std::mt19937 rng(3); std::normal_distribution<float> nd(0,1);
    const int N=(int)fs*12; juce::AudioBuffer<float> src(2,N);
    float lp1=0,lp2=0;
    for(int i=0;i<N;++i){ float env = 0.5f+0.5f*(float)std::pow(std::sin(i*2*M_PI*2/fs),8); // kick-ish pulses
      float n=nd(rng); lp1+=0.02f*(n-lp1); lp2+=0.3f*(nd(rng)-lp2);
      float l= 0.08f*(3*lp1*env + 0.4f*lp2), r=0.08f*(3*lp1*env + 0.4f*nd(rng)*0.3f); src.setSample(0,i,l); src.setSample(1,i,r);} 
    for(int pass=0;pass<4;++pass){
      p.requestMeterReset(); juce::AudioBuffer<float> b(src); juce::MidiBuffer mb; float pk=0;
      for(int o=0;o<N;o+=bs){ juce::AudioBuffer<float> sub(b.getArrayOfWritePointers(),2,o,std::min(bs,N-o)); p.processBlock(sub,mb);} 
      pk=std::max(b.getMagnitude(0,0,N),b.getMagnitude(1,0,N));
      float I=p.lufsIntegrated.load(); float g=*p.getAPVTS().getRawParameterValue("limGain");
      printf("pass %d: limGain %.1f dB -> Integrated %.2f LUFS, peak %.2f dBFS, GR L/M/H %.1f %.1f %.1f\n",pass,g,I,juce::Decibels::gainToDecibels(pk),p.grLow.load(),p.grMid.load(),p.grHigh.load());
      setP(p,"limGain", juce::jlimit(-12.f,24.f,g+(-14.f-I)));
    }
  }
  // 3) GUI snapshot
  { MasterChainAudioProcessor p; p.prepareToPlay(fs,bs);
    p.lufsIntegrated=-14.2f; p.lufsShort=-13.1f; p.lufsMomentary=-12.4f; p.grLow=-3.f; p.grMid=-1.5f; p.grHigh=-2.2f; p.grLimiter=-2.8f; p.outPeak=0.89f;
    setP(p,"lowGain",3.0f); setP(p,"highGain",2.0f); setP(p,"midGain",-2.5f); setP(p,"midFreq",400.f); setP(p,"midQ",1.2f); setP(p,"hpFreq",30.f); setP(p,"limGain",10.f);
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    { std::mt19937 rng(5); std::normal_distribution<float> nd(0,1); float a=0,b=0,c=0; juce::MidiBuffer mb;
      for(int blk=0; blk<200; ++blk){ juce::AudioBuffer<float> buf(2,bs);
        for(int i=0;i<bs;++i){ float w=nd(rng); a=0.99f*a+0.1f*w; b=0.9f*b+0.1f*w; c=0.5f*c+0.1f*w; float v=0.08f*(a+b+c); buf.setSample(0,i,v); buf.setSample(1,i,v*0.9f+0.01f*nd(rng)); }
        p.processBlock(buf,mb);
        if (blk%8==0) for (auto* c : ed->getChildren()) if (auto* an = dynamic_cast<SpectrumAnalyzer*>(c)) an->update(); } }
    ed->setVisible(true);
    auto img=ed->createComponentSnapshot(ed->getLocalBounds(),true,2.0f);
    juce::File f(juce::File::getCurrentWorkingDirectory().getChildFile("gui.png")); f.deleteFile(); juce::FileOutputStream os(f); juce::PNGImageFormat().writeImageToStream(img,os);
    printf("GUI %dx%d saved\n",ed->getWidth(),ed->getHeight());
  }
}
