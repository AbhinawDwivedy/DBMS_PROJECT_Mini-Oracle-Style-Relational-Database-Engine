#pragma once

#include "execution/executor.h"

namespace minidb {

/**
 * @brief Projection Executor
 * 
 * Projects specific columns from child tuples.
 */
class ProjectionExecutor : public Executor {
public:
    ProjectionExecutor(ExecutorPtr child, std::vector<ColumnID> columns,
                       const Schema& output_schema);
    
    void Open() override;
    bool Next(Tuple* tuple) override;
    void Close() override;
    
    const Schema& GetOutputSchema() const override { return output_schema_; }

private:
    ExecutorPtr child_;
    std::vector<ColumnID> columns_;
    Schema output_schema_;
};

}  // namespace minidb
