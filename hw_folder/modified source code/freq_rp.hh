#ifndef __MEM_CACHE_REPLACEMENT_POLICIES_FREQ_RP_HH__
#define __MEM_CACHE_REPLACEMENT_POLICIES_FREQ_RP_HH__

#include "mem/cache/replacement_policies/base.hh"
#include "params/FreqRP.hh"

struct FreqRPParams;

class FreqRP : public BaseReplacementPolicy
{
  protected:
    struct FreqReplData : ReplacementData
    {
        // 使用計數器代替時間戳記
        unsigned frequency;

        // 初始化頻率為 0
        FreqReplData() : frequency(0) {}
    };

  public:
    typedef FreqRPParams Params;

    FreqRP(const Params *p);
    ~FreqRP() {}

    // 當資料失效時，重置頻率為 0
    void invalidate(const std::shared_ptr<ReplacementData>& replacement_data) const override;
    
    // 存取時：遞增頻率 (這裡加入簡單的飽和機制，避免溢位)
    void touch(const std::shared_ptr<ReplacementData>& replacement_data) const override;

    // 插入時：設為 1
    void reset(const std::shared_ptr<ReplacementData>& replacement_data) const override;

    // 搜尋頻率最小者作為 Victim
    ReplaceableEntry* getVictim(const ReplacementCandidates& candidates) const override;

    std::shared_ptr<ReplacementData> instantiateEntry() override;
};

#endif