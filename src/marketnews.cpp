#include "marketnews.h"
#include <algorithm>
#include <cmath>
#include <cctype>
namespace morning {
namespace {
struct Rule { const char* symbol; double scale; int taiwan; std::vector<std::string> direct, sector; };
const std::vector<Rule> rules={
 {"NVDA",4,10,{"nvidia","nvda","輝達"},{"ai chip","gpu","ai accelerator"}},
 {"TSM",3,10,{"tsmc","taiwan semiconductor","tsm","台積電"},{"foundry","advanced packaging","cowos"}},
 {"UMC",3,10,{"united microelectronics","umc","聯電"},{"mature node","mature process"}},
 {"ASX",3,10,{"ase technology","日月光"},{"advanced packaging","chip packaging"}},
 {"AUOTY",4,8,{"au optronics","友達"},{"display panel"}},
 {"CHT",2,7,{"chunghwa telecom","中華電信"},{}},
 {"IMOS",4,8,{"chipmos","南茂"},{"chip testing"}},
 {"DLELY",4,9,{"delta electronics","台達電"},{"data center power"}},
 {"AMD",4,9,{"advanced micro devices","amd","超微"},{"ai chip","gpu"}},
 {"AVGO",4,9,{"broadcom","avgo","博通"},{"asic","custom ai chip"}},
 {"INTC",4,8,{"intel","intc","英特爾"},{"foundry","cpu"}},
 {"QCOM",3,8,{"qualcomm","qcom","高通"},{"smartphone chip"}},
 {"HIMX",4,8,{"himax","himx","奇景"},{"display driver"}},
 {"MU",4,10,{"micron","美光"},{"dram","hbm","nand","memory chip"}},
 {"SNDK",4,8,{"sandisk","sndk"},{"nand","ssd"}},
 {"WDC",4,8,{"western digital","wdc"},{"hard drive","hdd"}},
 {"STX",4,8,{"seagate","stx"},{"hard drive","hdd"}},
 {"SMCI",5,9,{"super micro computer","supermicro","smci"},{"ai server","server rack"}},
 {"DELL",4,9,{"dell","戴爾"},{"ai server","pc demand"}},
 {"MSFT",3,9,{"microsoft","msft","微軟"},{"ai spending","cloud capex","data center"}},
 {"AMZN",3,8,{"amazon","amzn","aws","亞馬遜"},{"cloud capex","data center"}},
 {"GOOGL",3,8,{"alphabet","google","googl"},{"cloud capex","data center"}},
 {"META",3,8,{"meta platforms","meta stock","meta shares","meta earnings"},{"ai spending","data center"}},
 {"ANET",4,8,{"arista networks","anet"},{"ethernet switch","data center network"}},
 {"CSCO",3,7,{"cisco","csco","思科"},{"network equipment"}},
 {"COHR",5,9,{"coherent corp","cohr"},{"optical transceiver","photonics","optical networking"}},
 {"LITE",5,9,{"lumentum","lite stock","lite shares"},{"optical transceiver","photonics","optical networking"}},
 {"MRVL",4,9,{"marvell","mrvl"},{"custom ai chip","asic","optical networking"}},
 {"AAPL",3,8,{"apple inc","apple stock","apple shares","aapl","iphone","蘋果"},{"smartphone demand"}},
 {"HPQ",3,7,{"hp inc","hpq"},{"pc demand"}},
 {"ASML",4,9,{"asml","艾司摩爾"},{"lithography","chip equipment"}},
 {"AMAT",4,9,{"applied materials","amat"},{"chip equipment","wafer fab"}},
 {"LRCX",4,8,{"lam research","lrcx"},{"chip equipment","wafer fab"}},
 {"KLAC",4,8,{"kla corp","kla corporation","klac"},{"chip equipment","wafer inspection"}},
 {"VRT",4,8,{"vertiv","vrt"},{"data center cooling","data center power"}},
 {"ETN",4,8,{"eaton","eaton corp"},{"data center power"}},
 {"MS",3,5,{"morgan stanley","摩根士丹利"},{"investment bank"}},
 {"JPM",3,5,{"jpmorgan","jp morgan","jpm"},{"bank earnings"}},
 {"GS",3,5,{"goldman sachs","高盛"},{"investment bank"}},
 {"^SOX",2.5,10,{"phlx semiconductor","philadelphia semiconductor","費城半導體","費半"},{"semiconductor stocks","chip stocks","chipmakers","semiconductor sector","晶片股"}},
 {"^IXIC",2,9,{"nasdaq composite","nasdaq","那斯達克"},{"tech stocks","technology stocks"}},
 {"^GSPC",1.5,8,{"s&p 500","s&p500","標普500"},{"wall street","us stocks","u.s. stocks"}},
 {"^DJI",1.5,7,{"dow jones","dow industrials","道瓊"},{"wall street","us stocks","u.s. stocks"}},
 {"^VIX",8,7,{"vix","fear index","恐慌指數"},{"risk off","risk-off","market volatility"}},
 {"DX-Y.NYB",.7,9,{"dollar index","dxy","美元指數"},{"federal reserve","fed rate","rate cut","rate hike","聯準會"}},
 {"TWD=X",.7,10,{"taiwan dollar","台幣","新台幣"},{"foreign capital","capital outflow"}},
 {"^TNX",4,9,{"treasury yield","10-year yield","bond yield","美債殖利率"},{"federal reserve","fed rate","rate cut","rate hike"}},
 {"CL=F",3,7,{"wti","west texas intermediate"},{"oil price","crude oil"}},
 {"BRENT",3,7,{"brent crude","brent oil"},{"oil price","crude oil"}},
 {"GC=F",2,5,{"gold price","gold futures"},{"safe haven"}},
 {"HG=F",3,7,{"copper price","copper futures"},{"industrial metals"}},
 {"NQ=F",2,8,{"nasdaq futures","nasdaq 100 futures"},{}},
 {"ES=F",2,7,{"s&p futures","s&p 500 futures"},{}},
 {"YM=F",2,6,{"dow futures","dow jones futures"},{}},
};
std::string lower(std::string x){for(char&c:x)if(static_cast<unsigned char>(c)<128)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return x;}
bool word(unsigned char c){return c<128&&(std::isalnum(c)||c=='_');}
bool contains(const std::string& hay,const std::string& needle){
 if(needle.empty())return false; size_t p=0;
 bool ascii=std::all_of(needle.begin(),needle.end(),[](unsigned char c){return c<128;});
 while((p=hay.find(needle,p))!=std::string::npos){
  size_t e=p+needle.size();
  if(!ascii||((p==0||!word(hay[p-1]))&&(e==hay.size()||!word(hay[e]))))return true;
  ++p;
 }return false;
}
bool any(const std::string& s,const std::vector<std::string>& keys){return std::any_of(keys.begin(),keys.end(),[&](const auto&k){return contains(s,k);});}
}
std::vector<Ranked> rank(const std::vector<Headline>& news,const std::map<std::string,Quote>& quotes,std::int64_t now){
 std::vector<Ranked> out; out.reserve(news.size());
 for(const auto& n:news){Ranked r; r.news=n;auto t=lower(n.title);
  bool dated=n.published>0&&n.published<=now; auto age=dated?now-n.published:0;
  if(dated)r.freshness=age<=3600?20:age<=6*3600?18:age<=12*3600?15:age<=24*3600?10:age<=48*3600?5:0;
  bool policy=any(t,{"tariff","tariffs","export control","export controls","export restriction","export restrictions","federal reserve","fed rate","關稅","出口管制","聯準會"});
  bool action=any(t,{"announces","imposes","raises","cuts","votes","approves","bans","extends","signs","new tariff","new tariffs","rate decision","宣布","實施","加徵","降息","升息"});
  r.priority=dated&&age<=24*3600&&policy&&action;
  for(const auto& a:rules){int strength=any(t,a.direct)?35:any(t,a.sector)?20:0;if(!strength)continue;
   auto it=quotes.find(a.symbol);bool valid=it!=quotes.end()&&it->second.ready&&std::isfinite(it->second.pct);
   double pct=valid?it->second.pct:0; r.links.push_back({a.symbol,strength,valid,pct});
   r.relevance=std::max(r.relevance,strength);r.taiwan=std::max(r.taiwan,a.taiwan);
   if(valid&&dated&&age<=48*3600)r.movement=std::max(r.movement,int(std::lround(35*std::min(1.0,std::abs(pct)/a.scale)*(strength/35.0))));
  }
  if(policy){r.relevance=std::max(r.relevance,20);r.taiwan=std::max(r.taiwan,9);}
  std::stable_sort(r.links.begin(),r.links.end(),[](auto&a,auto&b){return a.strength>b.strength;});
  r.score=r.movement+r.relevance+r.freshness+r.taiwan;out.push_back(std::move(r));
 }
 std::stable_sort(out.begin(),out.end(),[](const Ranked&a,const Ranked&b){if(a.priority!=b.priority)return a.priority>b.priority;if(a.score!=b.score)return a.score>b.score;auto at=a.freshness?a.news.published:0;auto bt=b.freshness?b.news.published:0;return at>bt;});
 return out;
}
}
