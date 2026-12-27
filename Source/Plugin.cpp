#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
using namespace juce;

class Proc : public AudioProcessor {
public:
  AudioProcessorValueTreeState state;
  pl::Engine eng; std::atomic<bool> hold{false}; std::atomic<float> level{0};
  bool wasHold=false, held[128]={}; int program=0;
  static AudioProcessorValueTreeState::ParameterLayout layout(){
    AudioProcessorValueTreeState::ParameterLayout l;
    for(int i=0;i<pl::NP;++i){ float d=i<pl::NP-1?(pl::P[0].v[i]-'0')/9.f:.75f;
      l.add(std::make_unique<AudioParameterFloat>(ParameterID{"p"+String(i),1},pl::NAMES[i],NormalisableRange<float>(0.f,1.f),d)); }
    return l; }
  Proc():AudioProcessor(BusesProperties().withOutput("Out",AudioChannelSet::stereo(),true)),state(*this,nullptr,"S",layout()){}
  void load(int n){ program=jlimit(0,pl::NPRE-1,n);
    for(int i=0;i<pl::NP-1;++i) state.getParameter("p"+String(i))->setValueNotifyingHost((pl::P[program].v[i]-'0')/9.f); }
  void prepareToPlay(double s,int) override { eng.prepare(s); for(auto& h:held) h=false; wasHold=false; }
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet()==AudioChannelSet::stereo(); }
  int top() const { for(int i=127;i>=0;--i) if(held[i]) return i; return -1; }
  void processBlock(AudioBuffer<float>& buf,MidiBuffer& midi) override {
    ScopedNoDenormals nd; buf.clear();
    for(int i=0;i<pl::NP;++i) eng.p[i]=state.getRawParameterValue("p"+String(i))->load();
    float bpm=185;
    if(auto* h=getPlayHead()) if(auto pos=h->getPosition()){
      if(auto b=pos->getBpm()) bpm=jmax(40.f,(float)*b);
      if(pos->getIsPlaying()) if(auto q=pos->getPpqPosition()) if(*q>=0) eng.beats=*q; }
    const bool hd=hold.load();
    if(hd!=wasHold){ wasHold=hd; if(hd) eng.noteOn(48,1.f); else if(top()<0) eng.noteOff(); }
    float* L=buf.getWritePointer(0); float* R=buf.getWritePointer(1); int done=0;
    for(const auto meta:midi){ const int at=jlimit(done,buf.getNumSamples(),meta.samplePosition);
      eng.render(L+done,R+done,at-done,bpm); done=at; const auto m=meta.getMessage();
      if(m.isNoteOn()){ held[m.getNoteNumber()]=true; eng.noteOn(m.getNoteNumber(),m.getFloatVelocity()); }
      else if(m.isNoteOff()){ held[m.getNoteNumber()]=false; const int t=top(); if(t>=0) eng.noteOn(t,.8f); else if(!wasHold) eng.noteOff(); }
      else if(m.isAllNotesOff()||m.isAllSoundOff()){ for(auto& h:held) h=false; eng.noteOff(); } }
    eng.render(L+done,R+done,buf.getNumSamples()-done,bpm);
    level=eng.level;
  }
  AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }
  const String getName() const override { return "Bloodcode"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 12; }
  int getNumPrograms() override { return pl::NPRE; }
  int getCurrentProgram() override { return program; }
  void setCurrentProgram(int i) override { if(i!=program) load(i); }
  const String getProgramName(int i) override { return pl::P[jlimit(0,pl::NPRE-1,i)].name; }
  void changeProgramName(int,const String&) override {}
  void getStateInformation(MemoryBlock& d) override { auto s=state.copyState(); s.setProperty("program",program,nullptr); if(auto x=s.createXml()) copyXmlToBinary(*x,d); }
  void setStateInformation(const void* d,int s) override { if(auto x=getXmlFromBinary(d,s)){ auto t=ValueTree::fromXml(*x); program=t.getProperty("program",0); state.replaceState(t); } }
};


static Path slab(Rectangle<float> r,float c){ Path p; p.startNewSubPath(r.getX()+c,r.getY()); p.lineTo(r.getRight(),r.getY()); p.lineTo(r.getRight(),r.getBottom()-c);
  p.lineTo(r.getRight()-c,r.getBottom()); p.lineTo(r.getX(),r.getBottom()); p.lineTo(r.getX(),r.getY()+c); p.closeSubPath(); return p; }
struct Look : LookAndFeel_V4 {
  Look(){ setColour(TextButton::buttonColourId,Colour(0xff1a0004)); setColour(TextButton::buttonOnColourId,Colour(0xffd1001c));
    setColour(ComboBox::backgroundColourId,Colour(0xff0d0002)); setColour(ComboBox::outlineColourId,Colour(0xffd1001c));
    setColour(PopupMenu::backgroundColourId,Colour(0xff0d0002)); setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xffd1001c)); }
  void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float v,float a0,float a1,Slider&) override {
    const Point<float> c(x+w*.5f,y+h*.5f); const float r=jmin(w,h)*.5f-3, a=a0+(a1-a0)*v;
    for(int i=0;i<=20;++i){ const float q=a0+(a1-a0)*i/20.f; g.setColour(i/20.f<=v?Colour(0xffff1a33):Colour(0xff3a0a10));
      g.drawLine({c.getPointOnCircumference(r*.8f,q),c.getPointOnCircumference(i%5?r*.95f:r*1.08f,q)},2.f); }
    Path oct; oct.addPolygon(c,8,r*.68f,a); g.setColour(Colour(0xff050001)); g.fillPath(oct);
    g.setColour(Colour(0xffd1001c)); g.strokePath(oct,PathStrokeType(1.5f+v*1.5f));
    Path blade; blade.addTriangle(c.getPointOnCircumference(r*.72f,a),c.getPointOnCircumference(r*.2f,a+2.3f),c.getPointOnCircumference(r*.2f,a-2.3f));
    g.setColour(Colours::white.interpolatedWith(Colour(0xffff1a33),v)); g.fillPath(blade); }
};

class Ed : public AudioProcessorEditor, private Timer {
  Proc& pr; Look look; Slider k[pl::NP]; Label lab[pl::NP];
  std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> at[pl::NP];
  ComboBox box; TextButton prev{"<"},next{">"},holdB{"HOLD"},mut{"MUTATE"}; Random rng;
public:
  Ed(Proc& p):AudioProcessorEditor(p),pr(p){
    setLookAndFeel(&look);
    for(int i=0;i<pl::NP;++i){ k[i].setSliderStyle(Slider::RotaryHorizontalVerticalDrag); k[i].setTextBoxStyle(Slider::NoTextBox,false,0,0);
      k[i].setPopupDisplayEnabled(true,false,this); addAndMakeVisible(k[i]);
      at[i]=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(pr.state,"p"+String(i),k[i]);
      lab[i].setText(String(pl::NAMES[i]).toUpperCase(),dontSendNotification); lab[i].setJustificationType(Justification::centred); addAndMakeVisible(lab[i]); }
    for(int i=0;i<pl::NPRE;++i) box.addItem(pl::P[i].name,i+1);
    box.setSelectedId(pr.program+1,dontSendNotification);
    box.onChange=[this]{ pr.load(box.getSelectedId()-1); };
    prev.onClick=[this]{ pr.load((pr.program+pl::NPRE-1)%pl::NPRE); };
    next.onClick=[this]{ pr.load((pr.program+1)%pl::NPRE); };
    holdB.setClickingTogglesState(true); holdB.setToggleState(pr.hold,dontSendNotification); holdB.onClick=[this]{ pr.hold=holdB.getToggleState(); };
    mut.onClick=[this]{ for(int i:{0,1,2,3,7,8,9,11,12}) pr.state.getParameter("p"+String(i))->setValueNotifyingHost(rng.nextFloat()); };
    for(Component* c:{(Component*)&box,(Component*)&prev,(Component*)&next,(Component*)&holdB,(Component*)&mut}) addAndMakeVisible(c);
    setSize(960,640); startTimerHz(30); }
  ~Ed() override { setLookAndFeel(nullptr); }
  void timerCallback() override { if(box.getSelectedId()!=pr.program+1) box.setSelectedId(pr.program+1,dontSendNotification); repaint(0,60,960,180); }
  void paint(Graphics& g) override {
    g.fillAll(Colour(0xff030000));
    const float lv=pr.level;
    g.setColour(Colour(0xffd1001c).withAlpha(.12f+lv*.25f)); for(int x=-200;x<960;x+=28) g.drawLine((float)x,0.f,x+200.f,640.f,1.f);
    g.setFont(FontOptions(40.f,Font::bold)); g.setColour(Colour(0xffff1a33)); g.drawText("BLOODCODE",20,12,300,44,Justification::left);
    const Rectangle<float> sc(16,66,928,170); g.setColour(Colour(0xff0b0001)); g.fillPath(slab(sc,26)); g.setColour(Colour(0xffd1001c)); g.strokePath(slab(sc,26),PathStrokeType(2.f));
    for(int i=0;i<128;++i){ const float v=jlimit(-1.f,1.f,pr.eng.scope[(pr.eng.sp+i*2)&255]*1.4f), h=2+std::abs(v)*76;
      g.setColour(Colour(0xffff1a33).interpolatedWith(Colours::white,std::abs(v)*.6f));
      g.fillRect(26+i*7.1f+(std::abs(v)>.5f?v*9:0.f),151-h,4.f,h*2); }
    static const char* T[4]={"FM CORE","GLITCH","MUTILATE","SPACE"};
    for(int c=0;c<4;++c){ const Rectangle<float> r(16+c*234.f,250,226,376);
      g.setColour(Colour(0xe6100003)); g.fillPath(slab(r,22)); g.setColour(Colour(0xffa00016)); g.strokePath(slab(r,22),PathStrokeType(1.5f));
      g.setColour(Colours::white); g.setFont(FontOptions(16.f,Font::bold)); g.drawText(T[c],r.withHeight(32).toNearestInt(),Justification::centred); }
  }
  void resized() override {
    prev.setBounds(330,20,34,28); box.setBounds(368,20,260,28); next.setBounds(632,20,34,28); mut.setBounds(720,20,110,28); holdB.setBounds(840,20,100,28);
    static const int map[4][6]={{0,1,2,13,14,15},{3,4,5,6,7,9},{8,10,11,12,16,23},{17,18,19,20,21,22}};
    for(int c=0;c<4;++c) for(int j=0;j<6;++j){ const int i=map[c][j], x=28+c*234+(j%2)*106, y=288+(j/2)*110;
      k[i].setBounds(x+10,y,76,76); lab[i].setBounds(x,y+76,96,20); } }
};
AudioProcessorEditor* Proc::createEditor(){ return new Ed(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){ return new Proc(); }
