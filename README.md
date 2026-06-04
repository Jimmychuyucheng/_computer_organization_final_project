# gem5 + NVMain Advanced Cache Architecture Project

本專案為計算機組織課程之期末專案。專案基於 **gem5 系統級模擬器** 與 **NVMain 非揮發性記憶體（PCM）模擬模組**，無中生有實現了硬體三階快取（L3 Last Level Cache）架構，並進一步於虛擬硬體中實作了自定義快取置換策略（Replacement Policy）與快取寫入策略（Write Policy）。

---

## 🛠️ 環境配置與編譯安裝 (Q1)

本專案建議於 **Ubuntu 18.04 LTS** 環境下進行架設，以確保相關相依套件與歷史版本原始碼之相容性。

### 1. 安裝系統相依套件
於終端機執行以下指令，安裝編譯所必需之基礎工具鏈、Python 開發庫及 Protocol Buffers 套件：
```bash
sudo apt update
sudo apt install build-essential git m4 scons zlib1g zlib1g-dev \
libprotobuf-dev protobuf-compiler libprotoc-dev libgoogle-perftools-dev \
python3-dev python3-six python libboost-all-dev pkg-config
```

### 2. 獲取原始碼與連動修改
1.下載助教指定之穩定歷史版本 gem5（Commit hash: 525ce650），並下載 NVMain 原始碼置於同一個主目錄下。
2.解除編譯衝突：編輯 NVmain/SConscript，註解掉第 36 行的 from gem5_scons import Transform（避免新舊版本 scons 語法衝突）。
3.新增配置參數定義：修改 gem5/configs/common/Options.py 約第 133 行處，加入以下程式碼以動態接收 NVMain 配置參數：
```python
for arg in sys.argv:
    if arg[:9] == "--nvmain-":
        parser.add_option(arg, type="string", default="NULL", help="Set NVMain configuration value for a parameter")
```
4.還原設定：前述修改完成後，將 NVmain/SConscript 中先前註解掉的指令還原，以利混和編譯。

### 3. 整合編譯與基本驗證
在 gem5 根目錄下呼叫 scons 進行結合 NVMain 外部模組的編譯：
```bash=
scons EXTRAS=../NVmain build/X86/gem5.opt -j6
```
編譯完成後，執行 Timing CPU 搭配 PCM 記憶體模型運行 Hello World 基準測試進行點火驗證：
```bash
./build/X86/gem5.opt configs/example/se.py -c tests/test-progs/hello/bin/x86/linux/hello \
--cpu-type=TimingSimpleCPU --caches --l2cache --mem-type=NVMainMemory \
--nvmain-config=../NVmain/Config/PCM_ISSCC_2012_4GB.config > q1_hello_terminal.txt 2>&1
```
終端機成功輸出 Hello world! 且於 m5out/stats.txt 中導出相關硬體數據即完成第一階段驗證。

---

## 🏗️ 啟用 L3 Last Level Cache 支援 (Q2)
原本的 gem5 預設拓樸為 CPU <-> L1 <-> L2 <-> Main Memory。本步驟目標為修改系統組態，於 L2 快取與系統總線（System Bus）之間「無中生有」串接第三階快取（L3 Cache），完成硬體線路的開通。
### 1. 修改檔案清單與勾線邏輯
- configs/common/Options.py：參照 L2 快取參數定義，新增 --l3cache 啟動開關，以及 --l3_size、--l3_assoc 與 --cacheline_size 等幾何幾何規格配置項。
- configs/common/Caches.py：複製並定義全新的 L3Cache 類別，繼承自基底 Cache 類別，並設定合理的預設延遲（Latency）與標籤存取時間（Tag Lookup Time）。
- src/mem/Xbar.py & src/cpu/BaseCPU.py：搜尋現有的 L2 控制埠與總線線路，複製並新增一組 l3 專屬的硬體埠連接線路。於 BaseCPU.py 中實現 addThreeLevelCacheHierarchy 函式，將資料流導線改為 L1 -> L2XBar -> L2 -> L3XBar -> L3 -> System MemBus。
- configs/common/CacheConfig.py：在核心的 config_cache 串接函式中加入判斷：系統必須在已啟用 L2 快取（options.l2cache）的前提下，才能進一步初始化並連接 L3 快取。

### 2. 實作驗證
帶上 --l3cache 參數點火執行模擬。檢查生成的 stats.txt 檔案，若能成功檢索到以 system.l3 為前綴的所有快取性能計數器（如 system.l3.demand_hits），即證明 L3 快取已在硬體層面成功通電運作。

---

## 📊 L3 快取關聯度效能評估實驗 (Q3)
本實驗旨在探討不同的硬體關聯度（Associativity）配置對 Quicksort 演算法執行效能與快取錯失率（Miss Rate）的實質影響。
### 1. 實驗設定
與 Scale-down 壓榨法若維持預設的大容量 L3 快取，由於 Quicksort 基準測試的記憶體足跡（Footprint）相較於快取太小，資料會被上層悉數攔截或在 L3 輕鬆裝下，導致 Miss Rate 呈現 Cold Miss 的 100% 盲區。


### 2.解決方案：
```bash
l1i=32KB --lid=64KB --l2=128KB --l3_size=512kB
```
 將 L3 快取等比例縮小。
- 2-Way（兩路組關聯）：資料受限於特定 Set 的 2 個位置之一，在高密集存取時極易產生衝突錯失（Conflict Miss）。
- Full-Way（全相聯）：打破 Set 限制，全關聯之 way 數即為總快取區塊數。
在本實驗中：Total Blocks = 512KB / 64B = 8192。

2. 精準實驗步驟與重導向指令為避免模擬輸出被互相覆蓋，並同時提取 stats.txt 與助教要求的 NVMain 終端機 Log，使用資料夾隔離機制分別執行：
建議:可以多嘗試不同的cache size
```bash
# full way:
./build/X86/gem5.opt configs/example/se.py -c tests/test-progs/quicksort/bin/x86/linux/quicksort --cpu-type=TimingSimpleCPU --caches --l2cache --l3cache --l1i_size=32kB --l1d_size=64kB --l2_size=128kB --l3_size=512kB --l3_assoc=8192 --mem-type=NVMainMemory --nvmain-config=../NVmain/Config/PCM_ISSCC_2012_4GB.config > q3_fullway_terminal.txt 2>&1
```

```bash
# 2 way:
./build/X86/gem5.opt configs/example/se.py -c tests/test-progs/quicksort/bin/x86/linux/quicksort --cpu-type=TimingSimpleCPU --caches --l2cache --l3cache --l1i_size=32kB --l1d_size=64kB --l2_size=128kB --l3_size=512kB --l3_assoc=2 --mem-type=NVMainMemory --nvmain-config=../NVmain/Config/PCM_ISSCC_2012_4GB.config > q3_2way_terminal.txt 2>&1
```

### 3,兩種更改cache_size方法:
一:使用指令直接在終端機修改
二:進入options.py調整default size與l3_assoc
---

## 🔄 Frequency-Based Replacement Policy (Q4)
本步驟修改了快取控制器的剔除機制，由預設的 LRU（Least Recently Used）改為基於存取頻率的 freqency based置換策略。

### 1. 原始碼變更
- 修改檔案：src/mem/cache/replacement_policies/freq_rp.hh, freq_rp.cc
- 核心邏輯：繼承 BaseReplacementPolicy，於自定義的 FreqReplData 結構體中引入 frequency 計數器欄位。
- 演算法運作機制：
當快取區塊被存取時，觸發 touch() 函式將該區塊的 frequency 累加遞增，並設置飽和上限（Saturated Counter）防止整數溢位。
當快取滿載、需要騰出空間時，觸發 getVictim() 遍歷目前 Set 內所有的候選區塊，精準比對並剔除 frequency 數值最低的 Victim 區塊。

### 2. 詳細步驟
#### 第一階段：定義替換策略 (C++ 實作)
你需要定義 FreqRP 類別，負責計算存取頻率並決定置換目標 。
- freq_rp.hh：宣告 FreqRP 類別，繼承 BaseReplacementPolicy。在內部結構體 FreqReplData 中增加一個 unsigned frequency 計數器。必須包含 #include "params/FreqRP.hh" 以存取系統生成的參數結構 。
- freq_rp.cc：實作 touch()（頻率遞增與飽和機制）、getVictim()（遍歷候選區塊並找出最小頻率者）以及 instantiateEntry() 。
工廠函式：在檔案最後實作 FreqRPParams::create()，這是將 Python 定義的參數傳遞給 C++ 物件的關鍵 。

#### 第二階段：註冊與編譯環境
將 C++ 程式碼納入 gem5 的建置系統中 。
- ReplacementPolicies.py：註冊 FreqRP 類別，指定對應的 cxx_class 與 cxx_header 。
- SConscript：在 gem5/src/mem/cache/replacement_policies/SConscript 中加入 Source('freq_rp.cc')，否則編譯器不會編譯你的檔案 。
- 執行編譯：使用 scons build/X86/gem5.opt -j [核心數] 進行增量編譯，若出現連結錯誤請先執行 scons -c 。

#### 第三階段：設定模擬器選項
修改 Python 設定檔，讓模擬器能透過命令行接受新的策略名稱 。
- configs/common/Options.py：在 addCommonOptions() 函式中加入 parser.add_option("--l3_rp", ...)，讓 --l3_rp 變成合法參數 。

#### 第四階段：串接 Cache 物件 (CacheConfig.py)
在 configs/common/CacheConfig.py 中，根據選項動態掛載策略 。
- 邏輯注入：在 if options.l3cache: 區塊內，於實例化 L3Cache 後，透過屬性指派掛載策略 ：
```Python
if options.l3_rp == 'FreqRP':
    system.l3.replacement_policy = FreqRP()
else:
    system.l3.replacement_policy = LRURP()
```
確保導入：檔案開頭務必包含 from m5.objects import FreqRP, LRURP, ... 。


### 3. 驗證方法
完成修改後重新執行編譯，並繳交原始 Policy（LRU）與自定義 Frequency-Based Policy 在相同環境下的 stats.txt 與 Log 檔案進行對比。
```bash
# LRU:
./build/X86/gem5.opt configs/example/se.py \
    --cmd=tests/test-progs/quicksort/bin/x86/linux/quicksort \
    --caches --l2cache --l3cache --l1i_size=512B --l1d_size=512B --l2_size=2kB --l3_size=4kB  --l3_rp=LRURP > lru_log2.txt
```
```bash
# Frequency-based:
./build/X86/gem5.opt configs/example/se.py \
    --cmd=tests/test-progs/quicksort/bin/x86/linux/quicksort \
    --caches --l2cache --l3cache --l3_rp=FreqRP > freq_log2.txt
```

---
A. 如果 LRU 的 Miss Rate 較低 (預期情況)
這代表 Quicksort 的存取模式更依賴「最新的」資料。你可以解釋為：

「LRU 的設計完全契合了分治演算法的特性，當程式切換到新的子陣列時，LRU 能及時更新快取空間，確保快取內始終存儲著當前運算的局部資料，因此對於 Quicksort 的表現優於 FreqRP。」

B. 如果 FreqRP 的 Miss Rate 較低 (可能情況)
這發生在你的 Cache 非常小（例如 Cache Size 只有幾個 Block）的時候。這代表該演算法的「樞紐元素（Pivot）」保護機制起了關鍵作用。你可以解釋為：

「儘管 FreqRP 面對頻繁切換的工作集有滯留問題，但因為 Quicksort 反覆對 Pivot 進行存取，FreqRP 有效地減少了 Pivot 重新載入的次數，在有限的 Cache 資源下發揮了其優勢。」

## 💾 Write Through Policy 實作與驗證 (Q5)
預設的 gem5 快取架構採用 Write Back（寫回）策略。本題目標為實作 Write Through（寫透）策略，確保快取的寫入資料能即時同步下放到非揮發性記憶體（PCM）中。

### 1. 快取核心核心原始碼修改
- 修改檔案：src/mem/cache/base.cc

- 核心勾線邏輯：
在快取接收到寫入請求並確認命中（Hit）時，強行攔截並加入穿透下發邏輯。若目標區塊具備可寫入權限，立刻建立一個 Clean 的寫入封包並推送至 writebacks 佇列：
```c++
if (blk->isWritable()) {
    PacketPtr writeclean_pkt = writecleanBlk(blk, pkt->req->getDest(), pkt->id);
    writebacks.push_back(writeclean_pkt);
}
```
#### 1. if (blk->isWritable())
- 背後原理：這行在確認當前快取區塊（Block）是可寫入的狀態（代表 CPU 發生了 Write Hit，資料已經成功寫入或即將更新到這一階 Cache 中）。

#### 2. PacketPtr writeclean_pkt = writecleanBlk(blk, pkt->req->getDest(), pkt->id);

- 關鍵機制：writecleanBlk 是 gem5 快取記憶體系統中非常核心的函式 。

- 它的作用是：「複製快取區塊內剛被更新的資料，並生成一個『乾淨寫回（WriteClean）』的封包（Packet）。」

- 在標準架構中，這個函式的真正意圖是把當前這階快取的資料「同步一份」丟給下一階（例如 L3 丟給 PCM 記憶體），但同時保持該快取區塊的狀態為 Clean（不標記為 Dirty） 。這完美符合了 Write Through 的精神——快取與底層記憶體隨時保持同步 。

#### 3. writebacks.push_back(writeclean_pkt);
- 發送排隊：你把剛剛生成的 writeclean_pkt 塞進了 writebacks 這個非同步的發送佇列（Queue）中。

- gem5 隨後會自動把這個佇列裡的封包透過 memSidePort 往下層匯流排推送 ，直接一路往下寫入底層的 NVMain (PCM) 。

💡 **總結來說：你強迫系統在每一次寫入命中快取時，都「當場」複製一份資料，偽裝成 WriteClean 封包直接外送到下一層記憶體 。這就是標準的寫直通（Write Through）行為 。**

### 2. 驗證方法
配合 multiply（矩陣相乘）基準測試進行硬體模擬。
```bash=
write through: 
./build/X86/gem5.opt configs/example/se.py -c tests/test-progs/multiply/bin/x86/linux/multiply --cpu-type=TimingSimpleCPU --caches --l2cache --l3cache --l3_size=512kB --l3_assoc=4  --mem-type=NVMainMemory --nvmain-config=../NVmain/Config/PCM_ISSCC_2012_4GB.config > q5_writethrough2.txt 2>&1

write back:
./build/X86/gem5.opt configs/example/se.py -c tests/test-progs/multiply/bin/x86/linux/multiply --cpu-type=TimingSimpleCPU --caches --l2cache --l3cache --l3_size=512kB --l3_assoc=4  --mem-type=NVMainMemory --nvmain-config=../NVmain/Config/PCM_ISSCC_2012_4GB.config > q5_writeback.txt 2>&1
```
注意：指令基本一樣，差別是修改code後再重新執行

- 科學驗證指標：由於 Write Through 策略會在每次 CPU 變更快取資料時，都即時向下一層硬體發送同步請求，因此透過檢查 NVMain 導出的最終統計報告，若發現「寫入請求數量（Write Requests）」相較於 Write Back 呈現數倍至數十倍的顯著飆升，即可在科學數據上鐵證 Write Through 策略已成功在虛擬晶片中正確運作。

---

- 📦 繳交檔案清單點驗
見hw_folder
