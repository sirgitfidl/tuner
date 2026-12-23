#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include <mutex>
#include <map>
using namespace juce;
using namespace spacefx;
struct Spec {const char* id; const char* text; float min,max,interval;};
constexpr Spec specs[]={{"low","Low width",0,200,.1f},{"split","Split",100,4000,1},{"high","High width",0,200,.1f},{"pan","Mid pan",-100,100,.1f},{"blend","Blend",0,100,.1f},{"depth","Depth",0,100,.1f},{"trim","Trim",-18,6,.1f},{"bypass","Bypass",0,1,1},{"monitor","Monitor",0,2,1},{"group","Group",1,8,1},{"colour","Colour",0,8,1}};
struct SpaceProcessor;
static std::recursive_mutex instanceMutex;
static std::map<int,SpaceProcessor*> units;
static int nextID=0;
struct SpaceProcessor final: AudioProcessor {
 int id=0;String label;
 AudioParameterFloat* par[ParamCount]{};
 Engine e;
 std::atomic<float> stats[2][5][4]{},pk{0};
 SpaceProcessor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)){
  for(int i=0;i<ParamCount;++i){
   auto s=specs[i];
   par[i]=new AudioParameterFloat(ParameterID{s.id,1},s.text,NormalisableRange<float>(s.min,s.max,s.interval),neutral[i]);
   addParameter(par[i]);
  }
  for(auto& bank:stats)for(auto& values:bank)for(int j=0;j<4;j++)values[j].store(j==3?-120.f:0.f);
  std::lock_guard<std::recursive_mutex> lock(instanceMutex);id=++nextID;label="Track "+String(id);units[id]=this;
 }
 ~SpaceProcessor() override{std::lock_guard<std::recursive_mutex> lock(instanceMutex);units.erase(id);}
 float val(int i)const{return par[i]->get();}
 Values values() const {Values v;for(int i=0;i<ParamCount;i++)v[i]=val(i);return v;}
 void set(int i,float x,bool gesture=true){
  auto p=par[i];if(gesture)p->beginChangeGesture();
  p->setValueNotifyingHost(p->convertTo0to1(jlimit(specs[i].min,specs[i].max,x)));
  if(gesture)p->endChangeGesture();
 }
 bool isBusesLayoutSupported(const BusesLayout& b)const override{return b.getMainInputChannelSet()==AudioChannelSet::stereo()&&b.getMainOutputChannelSet()==AudioChannelSet::stereo();}
 void prepareToPlay(double sr,int)override{e.prepare(sr,values());setLatencySamples(e.latency());}
 void releaseResources()override{}
 void processBlock(AudioBuffer<float>& a,MidiBuffer&)override{
  ScopedNoDenormals dn;if(a.getNumChannels()!=2||!e.n)return;
  e.process(a.getWritePointer(0),a.getWritePointer(1),a.getNumSamples(),values());
  for(int i=0;i<2;i++)for(int j=0;j<5;j++)for(int k=0;k<4;k++)stats[i][j][k].store(e.meters[i][j].val(k),std::memory_order_relaxed);
  pk.store(float(e.peak));
 }
 const String getName()const override{return "I Need My Space";}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return .15;}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}
 void getStateInformation(MemoryBlock& b)override{
  XmlElement xml("Space2");{std::lock_guard<std::recursive_mutex> lock(instanceMutex);xml.setAttribute("label",label);}
  for(int i=0;i<ParamCount;i++)xml.setAttribute(specs[i].id,double(val(i)));
  copyXmlToBinary(xml,b);
 }
 void setStateInformation(const void* data,int size)override{
  auto xml=getXmlFromBinary(data,size);if(!xml||!xml->hasTagName("Space2"))return;
  {std::lock_guard<std::recursive_mutex> lock(instanceMutex);label=xml->getStringAttribute("label",label).substring(0,16);}
  for(int i=0;i<ParamCount;i++){auto f=xml->getDoubleAttribute(specs[i].id,neutral[i]);if(std::isfinite(f))set(i,float(f),false);}
 }
 bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor()override;
};
static Colour rgb(unsigned c){return Colour(0xff000000u|c);}
static const auto bg=rgb(0x151a1e),panel=rgb(0x0c1013),iv=rgb(0xf2eee4),gold=rgb(0xe3bc7a),mint=rgb(0x83cebd),muted=rgb(0xb1b8b7);
static Colour hue(SpaceProcessor& u){
 unsigned palette[]={0xe3bc7a,0x83cebd,0x9ebdf7,0xdcacd6,0xe49274,0xabd284,0xbbaafa,0x8bd3e8};
 return rgb(palette[((u.val(Hue)>0?int(u.val(Hue)):u.id)-1)%8]);
}
class SpaceEditor final:public AudioProcessorEditor,private Timer {
 SpaceProcessor& host;
 int tab=0,band=0,page=0,chosen=0,moving=0,layout=-1;
 bool observe=false;
 Point<float> offset;
 Label nameField;
 ComboBox preset,groupBox;
 Slider controls[7];
 static constexpr int fields[]={Pan,Depth,Low,Split,High,Blend,Trim};
 bool changing[7]{};
 int touched[7]{};
 std::vector<int> links;
 SpaceProcessor* findUnit(int key){
  auto it=units.find(key);return it!=units.end()&&it->second->val(LinkGroup)==host.val(LinkGroup)?it->second:nullptr;
 }
 SpaceProcessor* active(){return tab?findUnit(chosen):&host;}
 void refresh(){
  if(layout!=tab){
   layout=tab;
   for(int i=0;i<7;++i){
    auto& slider=controls[i];
    slider.setSliderStyle(tab==0?Slider::RotaryHorizontalVerticalDrag:Slider::LinearHorizontal);
    slider.setTextBoxStyle(tab==0?Slider::TextBoxBelow:Slider::TextBoxAbove,false,110,22);
    slider.setColour(Slider::rotarySliderFillColourId,i==2?mint:gold);
    slider.setColour(Slider::rotarySliderOutlineColourId,rgb(0x41494b));
    slider.setBounds(25+138*i,tab==0?502:541,122,tab==0?104:70);
   }
  }
  links.clear();for(auto& it:units)if(it.second->val(LinkGroup)==host.val(LinkGroup))links.push_back(it.first);
  if(!findUnit(chosen))chosen=host.id;
  page=jlimit(0,int(links.size()-1)/8,page);
  auto* current=active();if(!current)return;
  for(int i=0;i<7;i++)if(!changing[i])controls[i].setValue(current->val(fields[i]),dontSendNotification);
  if(!nameField.isBeingEdited())nameField.setText(host.label,dontSendNotification);
  groupBox.setSelectedId(int(host.val(LinkGroup)),dontSendNotification);preset.setVisible(tab==0);
 }
 void timerCallback()override{
  std::lock_guard<std::recursive_mutex> lock(instanceMutex);refresh();repaint();
 }
 void applyPreset(){
  int a=preset.getSelectedId();if(!a)return;auto v=neutral;
  if(a==2){v[High]=110.5;v[Pan]=-2.2f;}if(a==3){v[High]=113;v[Pan]=5.2f;}
  if(a==4)v[High]=96;if(a==5){v[High]=124;v[Pan]=-4.5f;}
  if(a==6){v[Low]=40;v[Split]=130;}if(a==7){v[Low]=85;v[High]=140;v[Split]=320;}
  if(a==8)v[Low]=v[High]=0;
  for(int i=0;i<ParamCount;i++)if(i!=LinkGroup&&i!=Hue)host.set(i,v[i]);
  preset.setSelectedId(0,dontSendNotification);
 }
 float meter(SpaceProcessor& u,int j,int in=1){return u.stats[in][band][j].load();}
 Point<float> point(SpaceProcessor& u){
  return {355+258*(observe?meter(u,0):u.val(Pan)*.01f),
          196+244*(observe?jlimit(0.f,1.f,(meter(u,3)+60)/48):1-u.val(Depth)*.01f)};
 }
 void finishDrag(){
  if(auto* a=findUnit(moving)){a->par[Pan]->endChangeGesture();a->par[Depth]->endChangeGesture();}
  moving=0;
 }
public:
 explicit SpaceEditor(SpaceProcessor& owner):AudioProcessorEditor(&owner),host(owner),chosen(owner.id){
  std::lock_guard<std::recursive_mutex> lock(instanceMutex);
  setSize(1000,650);
  nameField.setEditable(true,true,false);nameField.setBounds(24,72,165,29);
  nameField.setColour(Label::backgroundColourId,panel);
  nameField.onTextChange=[this]{std::lock_guard<std::recursive_mutex> lk(instanceMutex);host.label=nameField.getText().substring(0,16);};
  addAndMakeVisible(nameField);
  groupBox.setBounds(237,72,99,29);for(int i=1;i<=8;i++)groupBox.addItem("Group "+String(i),i);
  groupBox.onChange=[this]{host.set(LinkGroup,float(groupBox.getSelectedId()));chosen=host.id;page=0;};
  addAndMakeVisible(groupBox);
  preset.setBounds(776,72,200,29);preset.setTextWhenNothingSelected("Starting points");
  preset.addItemList(StringArray{"Neutral","Guitar","Cello","Lead vocal","Harmony vocal","Narrow lows","Wide ambience","Mono reverb feed"},1);
  preset.onChange=[this]{applyPreset();};addAndMakeVisible(preset);
  for(int i=0;i<7;++i){
   auto& c=controls[i];auto f=fields[i];auto s=specs[f];
   c.setBounds(25+i*138,541,122,70);c.setRange(s.min,s.max,s.interval);
   c.setSliderStyle(Slider::LinearHorizontal);c.setTextBoxStyle(Slider::TextBoxAbove,false,110,24);
   c.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);
   c.setColour(Slider::thumbColourId,iv);c.setColour(Slider::trackColourId,i==2?mint:gold);
   c.setTextValueSuffix(f==Split?" Hz":f==Trim?" dB":" %");
   c.setDoubleClickReturnValue(true,neutral[f]);if(f==Split)c.setSkewFactorFromMidPoint(630);
   c.onDragStart=[this,i,f]{std::lock_guard<std::recursive_mutex> lk(instanceMutex);if(auto* a=active()){changing[i]=true;touched[i]=a->id;a->par[f]->beginChangeGesture();}};
   c.onValueChange=[this,i,f]{std::lock_guard<std::recursive_mutex> lk(instanceMutex);if(auto* a=changing[i]?findUnit(touched[i]):active())a->set(f,float(controls[i].getValue()),!changing[i]);};
   c.onDragEnd=[this,i,f]{std::lock_guard<std::recursive_mutex> lk(instanceMutex);if(auto* a=findUnit(touched[i]))a->par[f]->endChangeGesture();changing[i]=false;};
   addAndMakeVisible(c);
  }
  refresh();startTimerHz(30);
 }
 ~SpaceEditor()override{stopTimer();std::lock_guard<std::recursive_mutex> lock(instanceMutex);finishDrag();}
 void paint(Graphics& g)override{
  std::lock_guard<std::recursive_mutex> lock(instanceMutex);
  auto text=[&](String s,int x,int y,int w,Colour c,float sz=14.f){
   g.setColour(c);g.setFont(Font(FontOptions(sz)));g.drawText(s,x,y-13,w,26,Justification::centredLeft,true);};
  auto button=[&](String s,int x,int y,int w,bool on){
   g.setColour(on?gold:rgb(0x283035));g.fillRoundedRectangle(float(x),float(y),float(w),29.f,3.f);
   g.setColour(on?panel:iv);g.setFont(Font(FontOptions(14.f,Font::bold)));g.drawText(s,x,y,w,29,Justification::centred);};
  auto dot=[&](float x,float y,float r,Colour c){g.setColour(c);g.fillEllipse(x-r,y-r,r*2,r*2);};
  g.fillAll(bg);g.setColour(iv);g.setFont(Font(FontOptions("Georgia",29.f,Font::bold)));g.drawText("I Need My Space",24,8,312,45,Justification::centredLeft);
  text("VST3   /   2.1",332,31,145,gold);
  for(int i=0;i<3;i++)button(StringArray{"TRACK","MIX","SOUNDSTAGE"}[i],562+140*i,17,134,tab==i);
  dot(211,87,10,hue(host));text(String(int(links.size()))+" linked",349,86,83,muted);
  g.setColour(panel);g.fillRoundedRectangle(24,116,952,tab==0?335:373,8);
  if(!tab){
   text("SIDE WIDTH",47,151,200,mint,17);
   for(int i=0;i<3;i++)button(StringArray{"STEREO","MONO","SIDE"}[i],511+110*i,135,105,host.val(ListenMode)==i);
   button(host.val(SoftBypass)?"BYPASS":"ON",844,135,105,!host.val(SoftBypass));
   for(int i=0;i<3;i++){int y=200+100*i;g.setColour(rgb(0x354044));g.drawHorizontalLine(y,105,930);text(String(200-100*i)+"%",44,y,60,muted);}
   double sr=std::max(44100.,host.getSampleRate());
   for(int x=0;x<=825;x++){
    double hz=20*pow(1000.,x/825.);double ratio=tan(Engine::pi*hz/sr)/tan(Engine::pi*host.val(Split)/sr);
    double shape=1-1/(1+pow(ratio,4));double w=100+((1-shape)*host.val(Low)+shape*host.val(High)-100)*host.val(Blend)/100;
    Colour col=shape<.5?mint:gold;g.setColour(col.withAlpha(.13f));g.drawVerticalLine(105+x,float(400-w),401);
    g.setColour(col);g.fillRect(105+x,int(399-w),1,3);
   }
   for(int i=0;i<4;i++)text(StringArray{"20 Hz","200 Hz","2 kHz","20 kHz"}[i],89+275*i,417,60,muted);
   text(String(sr/1000,1)+" kHz     /     "+String(1000*host.getLatencySamples()/sr,1)+" ms",46,437,260,muted);
   text("Correlation   "+String(host.stats[1][0][2].load(),2),345,437,250,mint);
   text("Peak   "+String(Decibels::gainToDecibels(host.pk.load()),1)+" dBFS",730,437,210,gold);
  }else{
   for(int i=0;i<5;i++)button(StringArray{"ALL","< 150","150 - 500","500 - 4k","> 4k"}[i],431+88*i,72,84,band==i);
   button("<",880,72,44,false);button(">",931,72,44,false);
   if(tab==1){
    text("SOURCE",43,143,165,muted);text("BALANCE",275,143,122,muted);text("SIDE ENERGY",484,143,145,muted);text("CORR.",673,143,80,muted);text("RMS dBFS",760,143,110,muted);
   }else{
    text(observe?"QUIETER":"FAR",43,143,146,muted);text(observe?"LOUDER":"NEAR",43,468,150,muted);
    button("PLACE",460,126,98,!observe);button("MEASURE",563,126,110,observe);
    text("SOURCES",711,142,190,muted);
    for(int k=0;k<5;k++){g.setColour(rgb(k==2?0x485456:0x202a2e));g.drawVerticalLine(97+129*k,173,455);g.drawHorizontalLine(196+k*61,72,638);}
    for(int id:links)if(auto* a=findUnit(id)){
     auto p=point(*a);float rad=17+91*sqrtf(meter(*a,1));float a1=jlimit(.0f,.25f,(meter(*a,3)+70)/240);
     for(float f:{1.f,.78f,.56f}){g.setColour(hue(*a).withAlpha(a1));g.fillEllipse(p.x-rad*f,p.y-rad*f*.55f,2*rad*f,1.1f*rad*f);}
    }
    for(int pass=0;pass<2;pass++)for(int id:links)if((id==chosen)==bool(pass))if(auto* a=findUnit(id)){
     auto p=point(*a);if(pass){dot(p.x,p.y,14,iv);text(a->label,int(p.x)-47,int(p.y)-24,160,iv);}
     dot(p.x,p.y,12,panel);dot(p.x,p.y,9,hue(*a).withAlpha(a->val(SoftBypass)?.3f:1.f));
    }
   }
   for(int i=0;i<8&&page*8+i<int(links.size());i++)if(auto* a=findUnit(links[page*8+i])){
    int y=182+i*40,xx=tab==1?40:702;auto c=hue(*a);
    if(a->id==chosen){g.setColour(c.withAlpha(.11f));g.fillRect(xx-6,y-18,965-xx,36);}
    dot(float(xx+9),float(y),5,c);text(a->label,xx+24,y,150,iv,15);
    if(tab==1){
     for(int j=0;j<2;j++){
      int start=j?451:221;g.setColour(rgb(0x354044));g.drawHorizontalLine(y,float(start),float(start+182));
      for(int k=0;k<2;k++){float pos=start+(j?182*meter(*a,j,k):91*(1+meter(*a,j,k)));dot(pos,float(y),k?4:6,k?c:muted);if(!k)dot(pos,float(y),4,panel);}
     }
     text(String(meter(*a,2),2),676,y,70,c);text(String(meter(*a,3),1),778,y,85,iv);
    }
    button(a->val(SoftBypass)?"BYP":"ON",880,y-14,78,false);
   }
  }
  if(auto* a=active()){
   text(a->label,26,tab==0?466:511,173,hue(*a),18);
   text(a->val(ListenMode)?"MONITOR MODE ACTIVE":tab==2?"Drag to place    /    Ctrl locks depth    /    Shift locks pan":tab==1?"Hollow = input     /     Filled = output":"Click the name or colour to personalise this instance",225,tab==0?466:511,658,muted);
   if(tab)text(String(page+1)+" / "+String((int(links.size())+7)/8),895,512,70,muted);
  }
  for(int i=0;i<7;++i)text(specs[fields[i]].text,33+138*i,tab==0?490:532,118,muted,13);
  text(tab==2?"Halo = side energy    /    Brightness = signal level    /    Select overlapping sources in the list":"Meters precede downstream faders and shared reverb returns",27,629,940,muted);
 }
 void mouseDown(const MouseEvent& ev)override{
  std::lock_guard<std::recursive_mutex> lock(instanceMutex);
  int x=ev.x,y=ev.y;refresh();
  if(y>=17&&y<46&&x>=562&&x<976){tab=(x-562)/140;refresh();return;}
  if(y>=72&&y<101){
   if(x>=195&&x<=228){host.set(Hue,float((int(host.val(Hue))%8)+1));return;}
   if(tab&&x>=431&&x<871)band=(x-431)/88;
   if(tab&&x>=880&&x<976){page+=x<930?-1:1;refresh();}
   return;
  }
  if(!tab){
   if(y>=135&&y<164&&x>=511&&x<949){
    if(x>=844)host.set(SoftBypass,1-host.val(SoftBypass));else host.set(ListenMode,float(std::min(2,(x-511)/110)));
   }
   return;
  }
  if(y>=162&&y<482&&x>24&&x<970&&(tab==1||x>=696)){
   int idx=page*8+(y-162)/40;
   if(idx<int(links.size())){chosen=links[idx];if(auto* a=findUnit(chosen))if(x>=880&&x<958)a->set(SoftBypass,1-a->val(SoftBypass));}
   refresh();return;
  }
  if(tab!=2)return;
  if(y>=126&&y<156&&x>=460&&x<673){observe=x>=563;return;}
  if(x<75||x>635||y<174||y>462)return;
  float best=18;bool onPoint=false;
  for(auto id:links)if(auto* a=findUnit(id)){
   float distance=point(*a).getDistanceFrom(ev.position);
   if(distance<best||(distance==best&&id==chosen)){chosen=id;best=distance;onPoint=true;}
  }
  if(auto* a=active();a&&!observe){
   offset=onPoint?ev.position-point(*a):Point<float>{};
   moving=a->id;a->par[Pan]->beginChangeGesture();a->par[Depth]->beginChangeGesture();mouseDrag(ev);
  }
  refresh();
 }
 void mouseDrag(const MouseEvent& ev)override{
  std::lock_guard<std::recursive_mutex> lock(instanceMutex);
  if(auto* a=findUnit(moving)){
   auto p=ev.position-offset;
   if(!ev.mods.isShiftDown())a->set(Pan,(p.x-355)*100/258,false);
   if(!ev.mods.isCtrlDown())a->set(Depth,(440-p.y)*100/244,false);
  }
 }
 void mouseUp(const MouseEvent&)override{std::lock_guard<std::recursive_mutex> lock(instanceMutex);finishDrag();}
};
AudioProcessorEditor* SpaceProcessor::createEditor(){return new SpaceEditor(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new SpaceProcessor();}
