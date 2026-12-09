#include "marketnews.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace morning;
int main(){const long long now=1760000000;
 std::map<std::string,Quote> q{{"NVDA",{-6,true}},{"TSM",{-3,false}},{"MU",{5,true}},{"MS",{8,true}}};
 std::vector<Headline> n{{"Nvidia shares slide","test","a",now-60},{"TSMC shares fall","test","b",now-60},{"A summer music festival","test","c",now-60},{"Micron earnings","test","d",now-90*3600},{"US announces new tariffs","test","e",now-60},{"Nvidia rumor from future","test","f",now+3600},{"Nvidia news without time","test","g",0}};
 auto r=rank(n,q,now);assert(r.size()==n.size());assert(r[0].news.url=="a"&&r[0].score==100);for(size_t i=1;i<r.size();++i)assert(r[i-1].score>=r[i].score);for(auto &v:r)if(v.news.url=="e")assert(v.priority);
 for(auto&a:r){if(a.news.url=="b")assert(a.movement==0&&a.links[0].hasQuote==false);if(a.news.url=="c")assert(a.links.empty());if(a.news.url=="d"||a.news.url=="f"||a.news.url=="g")assert(a.movement==0&&a.freshness==0);}
 auto ties=rank({{"Other news","s","a",now-10},{"Other news","s","b",now-20}},q,now);assert(ties[0].news.url=="a");
 auto z=rank({{"Nvidia reports earnings","s","a",now-60}},{{"NVDA",{std::numeric_limits<double>::quiet_NaN(),true}}},now);assert(z[0].movement==0);
 std::cout<<"PASS: priority, direct/sector ranking, stale quotes, no false ticker, future/unknown timestamps, preservation, ties, NaN\n";
}
