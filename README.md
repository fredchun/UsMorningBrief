# 美股晨間報 R1.0 / US Morning Brief
獨立 Android Qt 6.8.3 C++ / QML 專案。保留 PreMarket R20.14 行情引擎與 FinanceEnglishReader 原有新聞來源；標題依美股行情關聯排序。兩種精簡桌面 Widget：六項行情加一則焦點新聞、五字單字表。
本階段為核心測試及 Android 整合骨架，尚非完整 APK。原有 PreMarket、大富貴不修改。套件 org.fred.morningbrief。
## 行情與新聞整合
PreMarket 基準 commit eb2cda10d61fd645d28a3805cd6607b1e91189b6。原有新聞來源/解析器尚待取得，不新增替代來源。原始標題、來源、URL、UTC timestamp（未知為0）送入 rank。使用當輪有效行情及 usQuoteReady，不採用 close_unconfirmed。其他標的未驗證時 ready=false。行情更新後重新排序，保留全部新聞。35異動＋35關聯＋20時效＋10台股關聯，重大政策事件優先；初始尺度未回測，關聯非因果。
## Android
本地 JSON 快取，六個標的依序 ^IXIC,^SOX,TSM,NVDA,台指期夜盤,DX-Y.NYB；台指期夜盤目前原 catalog 無資料，必須顯示缺漏而非代用其他期貨。updated 為真實快取日期時間，market 為 [{ready,pct}]，news 為 {title}，vocab 為 [{word,kk,zh}]。Qt JNI 呼叫 WidgetCache.publish；合併 manifest-fragment.xml，處理 morning_route。現有詞庫 SQLite 欄位相容後才能移植，不能另建互不相容詞庫。Widget 無網路更新；TTS 依裝置語音。
## CI
core-tests.yml 僅 C++ 單元測試，並非 APK workflow。正式 APK CI 待 Qt/新聞/Widget 資料橋接完成，沿用 Qt6.8.3 ARM64，需設定固定簽章 Secrets，未配置不得發布正式 APK。
