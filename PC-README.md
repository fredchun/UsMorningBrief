# UsMorningBrief PC R1.7.0

Desktop-only research branch. Existing Android main remains R1.6.5.

## Linux x86_64
Download the archive from the pc-r1.7.0 prerelease, extract it, and run Start-UsMorningBrief.sh. Ubuntu 22.04+ runtime (system X11/Wayland/OpenGL, OpenSSL and compatible fonts required). For Ubuntu, libxcb-cursor0 and libxkbcommon-x11-0 may be needed.

## From source
Install Qt 6.8.3 including qt5compat, CMake, Ninja, and rsvg-convert; generate Morning-icon.png with `rsvg-convert -w 512 -h 512 morning.svg -o Morning-icon.png`, then `cmake -S . -B build-pc -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build-pc`.

## 操作
點選「產業連動」，按更新行情；每輪原有行情擷取完成後自動保存到獨立 SQLite。11 組初始產業可編輯、增加或移除；名單不代表經驗證的供應鏈。每一日只以同輪、同美股交易日、有效資料排名；覆蓋率 70%，至少兩檔（單檔組例外）。參考收盤另標示；盤中資料只存檔，不加入收盤歷史排行。歷史比較使用目前的字典重新計算，最近 30 個有保存資料的交易日。台股僅對應名單，不另抓台股行情。未包含預測、迴歸、AI Token 或回測。

SQLite 路徑由畫面底部顯示。既有單字 SQLite、Android workflow 與 main 不修改。
