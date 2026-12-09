# 美股晨間報 R1.2.1 — headline integration preview
Original PreMarket market engine unchanged. Ported 15 default sources and headline relevance rules from FinanceEnglishReader_V4_9_22_OneFile.py. Search uses Bing then Google RSS as original. Qt asynchronous requests, six concurrent, timeout, no article prefetch. Re-rank when either update completes. Source errors do not block market. No manual JSON in UI. Original user-specific source settings, original article extraction/CNBC AMP, SQLite, AI translation, and end-to-end device tests pending. Private bundled user database not published. DXY/Taiwan night futures widget values pending verification. APK preview, signing same constraints as R1.1.

R1.2.1: explicit RSS timezone parsing, exact timestamp fixture and failure diagnostics; no market or source changes.

## R1.3
In-app public article extraction (JSON-LD and article paragraphs), original DeepSeek endpoint/model default and segment/KK conventions, market audit context. Explicit user-triggered AI only; API key is session memory only and never written to repo or logs. Direct public body fetch may fail on aggregators or paywalls; original link remains available. Full legacy Yahoo CAAS/CNBC/reader fallbacks and SQLite import/save not yet ported. English tap-to-speak. No market/ranking/feed changes. New parser and AI schema self-tests; live API and device acceptance pending.

## R1.3.1
Version shown in small text on market, news/reader and vocabulary screens, derived from the CMake project version. Gradle dependency cache and bounded retry for transient Maven/network errors. AI logic unchanged. R1.3 desktop tests passed but Android package failed on Maven HTTP 429; new APK pending CI.

## R1.4.0
Single existing PC-compatible SQLite at primary shared storage /DaFuGui/Data/finance_english_memory.sqlite. Android direct file access requires user-granted all-files access (Android 11+). The app opens only this path; explicit system file picker copies a user-selected standalone SQLite backup to a temporary file, validates schema and integrity, then installs only if no original exists. No empty fallback DB; no private bundled user data. Additive compatible fields only, transactions, preserve existing translations and word meanings. Article and word save, offline saved articles, widgets derived from DB. Android Keystore AES-GCM for API key in private prefs, not shared storage. Signing workflow unchanged. No device verification yet; existing older Android DB with pending WAL should be backed up/exported first.

## R1.4.1
Restore selected-article URL resolution and public-text fallback paths from the original Python reader: legacy Google RSS URL and RPC, Yahoo title search (high similarity required), CAAS, regional public pages, CNBC AMP, public Jina Reader URL. Bounded attempts and deadline, title/body checks, no credentials sent to public reader, no fabricated full article. No change to SQLite, feed ranking, market or signing. Live site tests pending.

## R1.4.2
Single endpoint: Yahoo CAAS (original URL), CNBC AMP, or original publisher. Necessary RSS redirect decoding only. No regional retries, title search, third-party reader, or racing. Each chosen endpoint is legacy-informed, not benchmarked for speed. Existing AI, SQLite and market behavior retained.

## R1.4.3
Adapted Yahoo Reader extraction and cleaning from archived FinanceEnglishReader Qt6 Ubuntu v1.1.6 Services.cpp (extractYahooReaderArticle, plainReaderLine, cleanParagraphs and articleTextIsComplete). Yahoo uses the original public Reader URL exclusively; CNBC and other sources use direct publisher URLs as in FinanceEnglishMemory v0.2.6 NewsService.cpp. No alternative URL retries. Existing JSON-LD/HTML parser retained for direct sites; completeness gate added. Strict descending score and normalized title/URL deduplication; direct links preferred to RSS redirects. Existing AI, signing, SQLite unchanged. User authorized live Android testing before actual network success is available here.

## R1.4.4
R1.4.3 user device confirmed CNBC only. Preserve CNBC route and parser. Restore v1.1.6 Google RPC escaped JSON decoding and other direct publisher HTML article/main/embedded JSON paragraph parsing within the original response. Add HTTP status, final host, byte count, elapsed and parser rejection diagnostics. Reuters short-wire acceptance limited to actual Reuters source and prose. No additional network fallback endpoints. Live non-CNBC verification pending.

## R1.4.5
Yahoo headline collection now uses the archived original stock-market-news listing endpoint, with SSR anchor and structured JSON parsing on that single response. No fabricated slug titles or publication dates; unknown dates remain unverified. Google RSS RPC uses explicit percent-encoded form data equivalent to Python urllib.parse.urlencode, original Fbv4je two-field request, decoded signature, cookie jar, and response error detail. CNBC/NVIDIA article parsing retained; only visible escaped HTML entities normalized after acceptance. No additional fallback endpoints. Device network validation pending.

## R1.4.6
Investing.com stock news now uses only https://www.investing.com/rss/news_25.rss instead of Bing/Google search. Accept only HTTPS Investing.com article paths ending with a numeric article ID; remove tracking query/fragment and discard old cached Investing.com intermediary URLs. Other sources, body parser, AI, database and signing unchanged. RSS live connectivity and publisher redirects not yet verified on Android; no fallback added.

## R1.4.7
Google redirect protocol updated from maintained SSujitX/google-news-url-decoder (2026-09): /rss/articles/{id} with original locale, signature and timestamp from same element, four-field Fbv4je envelope and request id, exact form encoding, same-origin redirects, X-Same-Domain header. Persist resolved publisher URL in current reader immediately even if body parsing fails. Existing successful direct sources and all body parsing unchanged. CI invokes actual Qt ArticleReader on a real Reuters RSS item and logs stages, resolved URL and paragraph count (not full copyrighted body). Live probe failure does not masquerade as a compile failure or a success; device APK remains a preview. No alternate endpoints or retries.

## R1.4.8
Replace Reuters direct/search slot (401 on device) with Investing.com Economy public RSS news_14.rss, without falsely labeling all items Reuters. Original Investing.com Stocks RSS retained. Remove stale Reuters search URLs from headline cache only. No authentication bypass, no fallback. Federal Reserve administrative press releases get a narrowly scoped short-notice acceptance check on the official HTTPS press-release page after title match, excluding contact/navigation boilerplate and requiring substantive institutional action and topic match. All other body extraction and Google decoding unchanged. Live CI probes for Investing Economy and the observed First Bancorp Fed notice; verify logs, not job success alone.

## R1.4.9
Fed release parser now targets the balanced official article div, anchors on the matched release heading, retains short action details and line breaks, stops before media/contact/footer content, and uses source-specific validation instead of general length rules. CI probes both exact user-reported official Fed URLs (enforcement20261112a.htm and other20261120a.htm). HTTP 401 is explicitly reported as authentication required; MarketWatch headlines remain, no authentication bypass, no alternative endpoint. All other successful body parsers, ranking, data and AI unchanged. Live probes and Android verification pending.
