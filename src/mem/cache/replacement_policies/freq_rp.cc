#include "mem/cache/replacement_policies/freq_rp.hh"
#include <cassert>
#include <algorithm> // 為了 std::numeric_limits
#include "params/FreqRP.hh" // 確保你有對應的 Python 參數定義

FreqRP::FreqRP(const Params *p) : BaseReplacementPolicy(p) {}

void FreqRP::invalidate(const std::shared_ptr<ReplacementData>& replacement_data) const {
    std::static_pointer_cast<FreqReplData>(replacement_data)->frequency = 0;
}

void FreqRP::touch(const std::shared_ptr<ReplacementData>& replacement_data) const {
    auto data = std::static_pointer_cast<FreqReplData>(replacement_data);
    // 增加頻率，並設定飽和上限 (例如 65535) 以防溢位 
    if (data->frequency < 65535) {
        data->frequency++;
    }
}

void FreqRP::reset(const std::shared_ptr<ReplacementData>& replacement_data) const {
    std::static_pointer_cast<FreqReplData>(replacement_data)->frequency = 1;
}

ReplaceableEntry* FreqRP::getVictim(const ReplacementCandidates& candidates) const {
    assert(candidates.size() > 0);

    // 尋找頻率最低的區塊 
    ReplaceableEntry* victim = candidates[0];
    unsigned min_freq = std::static_pointer_cast<FreqReplData>(candidates[0]->replacementData)->frequency;

    for (const auto& candidate : candidates) {
        unsigned cand_freq = std::static_pointer_cast<FreqReplData>(candidate->replacementData)->frequency;
        if (cand_freq < min_freq) {
            min_freq = cand_freq;
            victim = candidate;
        }
    }
    return victim;
}

std::shared_ptr<ReplacementData> FreqRP::instantiateEntry() {
    return std::shared_ptr<ReplacementData>(new FreqReplData());
}

// 確保 freq_rp.cc 結尾有這段
FreqRP*
FreqRPParams::create()
{
    return new FreqRP(this);
}