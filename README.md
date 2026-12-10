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

## R1.5.0 Android Widget Edition
Freeze news and article parser at R1.4.9. Native market widget: 6 symbols matched by symbol, red up/green down, actual cache time/trading date, explicit old-cache label on render, unavailable DXY/night values stay --; Update opens main activity and triggers the existing manual market/news refresh. Vocabulary widget: separate picker label, newest-first, read-only direct refresh from existing /DaFuGui/Data/finance_english_memory.sqlite on request or initial empty cache with permission, no migration/copy, preserve last cache on errors, per-widget offset, 3–5 words depending on height, default target 4x4, tap word TTS without launching Qt, exact displayed word in intent. Dark red/gold rounded cards, resize, no periodic network or alarms. App publishes compact vocabulary-only display snapshot and preserves native cache if DB has not loaded. No signature or database schema changes. Android launcher and TTS device testing pending. CI skips redundant live news probes for widget-only edition; desktop parser tests retained.

## R1.5.1
On validated DeepSeek analysis completion, save all returned vocabulary and its associated article in one atomic transaction using the existing shared database. Preserve existing nonempty vocabulary fields, deduplicate, publish widget display data after commit. If authorization/import or storage fails, retain an app-private atomic pending-save journal (not a second SQLite DB), retry after the existing database is opened/refreshed; journal is removed after successful save, and can be lost on uninstall. No creation or replacement of original SQLite. Reader vocabulary cards dark red with gold outline, no individual + button; show actual save result and inline permission/import or retry action. No changes to network, article extraction, widgets or signing. Android test pending.

## R1.5.2
User requested simple API key persistence in existing shared SQLite without a password or encryption. Add only morningbrief_ai_settings singleton table, parameterized read/write, automatic load after DB authorization/open, one-time migration of legacy private Keystore key if SQL has no key, explicit new key wins. No key in logs, Widget cache, source or pending vocabulary journal. Shared database is sensitive: anyone with file access can read the key; do not publish it. No new database. Existing signing configuration and all other features unchanged. Fixture tests use dummy values only. Device testing pending.

## R1.5.3 — Documents storage
Android shared SQLite now uses `/storage/emulated/0/Documents/DaFuGui/finance_english_memory.sqlite` (app and widget). If missing, a compatible existing `/DaFuGui/Data/finance_english_memory.sqlite` is migrated by SQLite VACUUM INTO with schema and integrity verification, without overwriting the destination or deleting the old database. No empty fallback DB. Existing all-files permission and explicit import retained. News parser and widget UI unchanged. API key remains in the user-authorized shared SQLite as in R1.5.2; protect the database file. Android device verification pending.

## R1.5.4 — storage usability
API key saves immediately via existing Android Keystore fallback without file permissions; pending values synchronize into the single shared SQLite when available. Explicit Create New DB only when neither current nor known legacy DB exists; no overwrite. Existing direct-file permission is still required by Android for shared writable SQLite. Actual database status displayed. Activity reference fixes missing picker routing. News and widgets unchanged. Device verification pending.

## R1.5.5 — fixed permanent signing
Signing uses the repository Actions secret MORNINGBRIEF_SIGNING_BUNDLE, containing a private PKCS12 and password. Never commit this bundle. The certificate SHA256 is pinned to 041edd9f50cd69cf1b8c363aaf3975b6623745215d84be718e6d71f067cccf15. Missing or mismatched signing configuration fails the build; no temporary key generation. A one-time migration from older ephemeral signatures is required; preserve shared DB before uninstalling. R1.5.4 app functionality unchanged.

## R1.5.6 — manual direct SQLite loading
News return button has explicit text and stronger contrast. No import, create-new or file-copy flow. Place the existing finance_english_memory.sqlite in Documents/DaFuGui, then Load SQLite; reload reopens the same file. Startup opens an already-present file; no background polling. Storage permission only when Android requires it. Pending vocabulary is kept and flushed to the loaded SQLite; key saving remains independent. Existing private signing pipeline, news extraction and widgets unchanged.

## R1.5.7 — local-first news reading
Compact one-line SQLite status; all database controls under settings. Check canonical URL and title against complete saved AI analyses before network fetch, at publisher URL and before any AI request. Store full results even with zero vocabulary; existing pending journal is reusable until SQLite is loaded. Cache includes source/feed URLs, article content hash, translations and vocabulary; older analyses checked for matching hash and complete segment alignment. No automatic AI requests. Historical analysis labeled old. Same signing pipeline.

## R1.5.8 — unified local collections and home widgets
Collections include pending journal articles, count and newest-first order, with direct offline reopen and no AI. Manual collection can persist to the pending journal if the fixed SQLite is unavailable. Pending vocabulary is deduplicated with SQLite vocabulary and mirrored to home widget; native sync retains pending and last successful snapshot on I/O errors. Android widget settings entry supports pinning both widgets (launcher confirmation required), count check and manual local sync. Widget height controls number of rows. No scheduled network requests. Fixed certificate unchanged. Device acceptance pending.

## R1.5.9 — initialize shared folder
Create Documents/DaFuGui on startup, manual reload, and return from Android storage permission settings; no database is created or overwritten. Show creation failures explicitly and load existing SQLite if available after permission is granted. Test verifies directory creation without creating a database. Same fixed certificate, collection and widgets unchanged.

## R1.6.0 — actual shared SQLite initialization
When the authorized target directory contains no database, check known prior Android locations (both spelling variants and Documents), migrate a verified SQLite snapshot if found, otherwise initialize a compatible schema in a temporary file and publish by non-overwriting rename. Old database is never deleted; failure to migrate blocks empty initialization. Normal refresh commits pending articles and vocabulary only after verified database open; pending journal is retained on errors. No AI requests. Existing database, fixed signing, collection and widget behavior unchanged. Device acceptance pending.

## R1.6.1 — scrollable native home widgets
Both widgets use native ListView with RemoteViewsService for large cached collections, no paging buttons, tap vocabulary to speak and tap news to open the selected article (local-first). The market widget uses two compact 10sp quote lines and 9sp cache timestamp; the remaining space is the scrollable English headline list. Existing widget IDs and fixed signature retained. No automatic market/network/AI calls; refresh remains manual. Device validation pending.
