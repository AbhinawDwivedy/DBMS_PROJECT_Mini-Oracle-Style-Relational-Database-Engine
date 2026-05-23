#pragma once

#include "common/types.h"
#include "common/rid.h"
#include "storage/tuple.h"
#include "catalog/schema.h"
#include <memory>
#include <vector>

namespace minidb {

/**
 * @brief Base class for query executors (Volcano Model)
 * 
 * Implements the iterator pattern for pipelined execution:
 * - Open(): Initialize the operator
 * - Next(): Get the next tuple (returns false when exhausted)
 * - Close(): Clean up resources
 * 
 * Oracle Parallel: Similar to Oracle's row source execution model
 */
class Executor {
public:
    virtual ~Executor() = default;
    
    /**
     * Initialize the executor
     */
    virtual void Open() = 0;
    
    /**
     * Get the next tuple
     * @param tuple Output tuple
     * @return true if a tuple was returned, false if exhausted
     */
    virtual bool Next(Tuple* tuple) = 0;
    
    /**
     * Clean up resources
     */
    virtual void Close() = 0;
    
    /**
     * Get output schema
     */
    virtual const Schema& GetOutputSchema() const = 0;
    
    /**
     * Reset iterator (for nested loops)
     */
    virtual void Reset() { Close(); Open(); }

protected:
    Executor() = default;
};

using ExecutorPtr = std::unique_ptr<Executor>;

}  // namespace minidb
