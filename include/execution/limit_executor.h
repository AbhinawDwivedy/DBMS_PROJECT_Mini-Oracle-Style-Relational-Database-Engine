#pragma once

#include "execution/executor.h"

namespace minidb {

class LimitExecutor : public Executor {
public:
    LimitExecutor(ExecutorPtr child, int limit)
        : child_(std::move(child)), limit_(limit), count_(0) {}

    void Open() override {
        child_->Open();
        count_ = 0;
    }

    bool Next(Tuple* tuple) override {
        if (limit_ >= 0 && count_ >= limit_) {
            return false;
        }
        
        if (child_->Next(tuple)) {
            count_++;
            return true;
        }
        
        return false;
    }

    void Close() override {
        child_->Close();
    }
    
    const Schema& GetOutputSchema() const override { return child_->GetOutputSchema(); }
    void Reset() override { Open(); }

private:
    ExecutorPtr child_;
    int limit_;
    int count_;
};

}  // namespace minidb
