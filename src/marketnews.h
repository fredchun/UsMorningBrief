#pragma once
#include <string>
#include <vector>
#include <map>
#include <cstdint>
namespace morning {
struct Quote { double pct=0; bool ready=false; };
struct Headline { std::string title, source, url; std::int64_t published=0; };
struct Link { std::string symbol; int strength=0; bool hasQuote=false; double pct=0; };
struct Ranked { Headline news; std::vector<Link> links; int score=0, movement=0, relevance=0, freshness=0, taiwan=0; bool priority=false; };
std::vector<Ranked> rank(const std::vector<Headline>&, const std::map<std::string,Quote>&, std::int64_t now);
}
