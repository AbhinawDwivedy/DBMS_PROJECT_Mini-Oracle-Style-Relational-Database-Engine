#pragma once

#include "execution/executor.h"
#include "parser/ast.h"
#include <vector>
#include <algorithm>

namespace minidb {

class SortExecutor : public Executor {
public:
    SortExecutor(ExecutorPtr child, const std::vector<SelectStmt::OrderBy>& order_by)
        : child_(std::move(child)), order_by_(order_by) {}

    void Open() override;
    bool Next(Tuple* tuple) override;
    void Close() override;
    
    const Schema& GetOutputSchema() const override { return child_->GetOutputSchema(); }
    void Reset() override { cursor_ = 0; }

private:
    ExecutorPtr child_;
    std::vector<SelectStmt::OrderBy> order_by_;
    std::vector<Tuple> tuples_;
    size_t cursor_ = 0;
};

}  // namespace minidb
