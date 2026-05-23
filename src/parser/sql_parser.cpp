#include "parser/sql_parser.h"
#include <algorithm>
#include <cctype>
#include <unordered_map>
#include <sstream>

namespace minidb {

// ============================================================================
// Expression ToString
// ============================================================================

std::string Expression::ToString() const {
    switch (type) {
        case ExpressionType::COLUMN_REF: {
            const auto& col = std::get<ColumnRef>(data);
            if (col.table_name.empty()) {
                return col.column_name;
            }
            return col.table_name + "." + col.column_name;
        }
        case ExpressionType::CONSTANT:
            return std::get<Constant>(data).value.ToString();
        case ExpressionType::COMPARISON: {
            const auto& comp = std::get<std::unique_ptr<Comparison>>(data);
            return "(" + comp->left->ToString() + " " + 
                   ComparisonOpToString(comp->op) + " " + 
                   comp->right->ToString() + ")";
        }
        case ExpressionType::AND: {
            const auto& andExpr = std::get<std::unique_ptr<AndExpr>>(data);
            return "(" + andExpr->left->ToString() + " AND " + 
                   andExpr->right->ToString() + ")";
        }
        case ExpressionType::OR: {
            const auto& orExpr = std::get<std::unique_ptr<OrExpr>>(data);
            return "(" + orExpr->left->ToString() + " OR " + 
                   orExpr->right->ToString() + ")";
        }
        case ExpressionType::AGGREGATION: {
            const auto& agg = std::get<Aggregation>(data);
            std::string agg_name;
            switch (agg.type) {
                case AggregationType::COUNT: agg_name = "COUNT"; break;
                case AggregationType::SUM: agg_name = "SUM"; break;
                case AggregationType::AVG: agg_name = "AVG"; break;
                case AggregationType::MIN_VAL: agg_name = "MIN"; break;
                case AggregationType::MAX_VAL: agg_name = "MAX"; break;
                default: agg_name = "UNKNOWN";
            }
            return agg_name + "(" + agg.column_name + ")";
        }
        default:
            return "UNKNOWN";
    }
}

// ============================================================================
// Tokenizer Implementation
// ============================================================================

Tokenizer::Tokenizer(const std::string& input)
    : input_(input), pos_(0), line_(1), column_(1), has_peeked_(false) {}

char Tokenizer::CurrentChar() const {
    if (pos_ >= input_.size()) return '\0';
    return input_[pos_];
}

char Tokenizer::PeekChar() const {
    if (pos_ + 1 >= input_.size()) return '\0';
    return input_[pos_ + 1];
}

void Tokenizer::Advance() {
    if (pos_ < input_.size()) {
        if (input_[pos_] == '\n') {
            line_++;
            column_ = 1;
        } else {
            column_++;
        }
        pos_++;
    }
}

void Tokenizer::SkipWhitespace() {
    while (pos_ < input_.size() && std::isspace(CurrentChar())) {
        Advance();
    }
}

void Tokenizer::SkipComment() {
    if (CurrentChar() == '-' && PeekChar() == '-') {
        while (CurrentChar() != '\n' && CurrentChar() != '\0') {
            Advance();
        }
    }
}

bool Tokenizer::HasMoreTokens() const {
    return pos_ < input_.size() || has_peeked_;
}

Token Tokenizer::PeekToken() {
    if (!has_peeked_) {
        peeked_token_ = NextToken();
        has_peeked_ = true;
    }
    return peeked_token_;
}

static const std::unordered_map<std::string, TokenType> keywords = {
    {"SELECT", TokenType::SELECT},
    {"FROM", TokenType::FROM},
    {"WHERE", TokenType::WHERE},
    {"INSERT", TokenType::INSERT},
    {"INTO", TokenType::INTO},
    {"VALUES", TokenType::VALUES},
    {"CREATE", TokenType::CREATE},
    {"TABLE", TokenType::TABLE},
    {"INDEX", TokenType::INDEX},
    {"ON", TokenType::ON},
    {"AND", TokenType::AND},
    {"OR", TokenType::OR},
    {"NOT", TokenType::NOT},
    {"NULL", TokenType::NULL_TOKEN},
    {"PRIMARY", TokenType::PRIMARY},
    {"KEY", TokenType::KEY},
    {"EXPLAIN", TokenType::EXPLAIN},
    {"DELETE", TokenType::DELETE},
    {"UPDATE", TokenType::UPDATE},
    {"SET", TokenType::SET},
    {"BETWEEN", TokenType::BETWEEN},
    {"IN", TokenType::IN},
    {"LIKE", TokenType::LIKE},
    {"IS", TokenType::IS},
    {"INT", TokenType::INT},
    {"INTEGER", TokenType::INTEGER},
    {"BIGINT", TokenType::BIGINT},
    {"FLOAT", TokenType::FLOAT},
    {"DOUBLE", TokenType::DOUBLE},
    {"VARCHAR", TokenType::VARCHAR},
    {"CHAR", TokenType::CHAR},
    {"BOOLEAN", TokenType::BOOLEAN},
    {"GROUP", TokenType::GROUP},
    {"BY", TokenType::BY},
    {"HAVING", TokenType::HAVING},
    {"ORDER", TokenType::ORDER},
    {"ASC", TokenType::ASC},
    {"DESC", TokenType::DESC},
    {"LIMIT", TokenType::LIMIT},
    {"COUNT", TokenType::COUNT},
    {"SUM", TokenType::SUM},
    {"AVG", TokenType::AVG},
    {"MIN", TokenType::MIN},
    {"MAX", TokenType::MAX}
};

TokenType Tokenizer::GetKeywordType(const std::string& word) {
    std::string upper = word;
    std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
    
    auto it = keywords.find(upper);
    if (it != keywords.end()) {
        return it->second;
    }
    return TokenType::IDENTIFIER;
}

Token Tokenizer::ReadIdentifierOrKeyword() {
    int start_line = line_;
    int start_column = column_;
    std::string value;
    
    while (std::isalnum(CurrentChar()) || CurrentChar() == '_') {
        value += CurrentChar();
        Advance();
    }
    
    TokenType type = GetKeywordType(value);
    return Token(type, value, start_line, start_column);
}

Token Tokenizer::ReadNumber() {
    int start_line = line_;
    int start_column = column_;
    std::string value;
    bool has_dot = false;
    
    while (std::isdigit(CurrentChar()) || CurrentChar() == '.') {
        if (CurrentChar() == '.') {
            if (has_dot) break;
            has_dot = true;
        }
        value += CurrentChar();
        Advance();
    }
    
    TokenType type = has_dot ? TokenType::FLOAT_LITERAL : TokenType::INTEGER_LITERAL;
    return Token(type, value, start_line, start_column);
}

Token Tokenizer::ReadString() {
    int start_line = line_;
    int start_column = column_;
    char quote = CurrentChar();
    Advance();  // Skip opening quote
    
    std::string value;
    while (CurrentChar() != quote && CurrentChar() != '\0') {
        if (CurrentChar() == '\\' && PeekChar() == quote) {
            Advance();
        }
        value += CurrentChar();
        Advance();
    }
    
    if (CurrentChar() == quote) {
        Advance();  // Skip closing quote
    }
    
    return Token(TokenType::STRING_LITERAL, value, start_line, start_column);
}

Token Tokenizer::NextToken() {
    if (has_peeked_) {
        has_peeked_ = false;
        return peeked_token_;
    }
    
    SkipWhitespace();
    SkipComment();
    SkipWhitespace();
    
    if (CurrentChar() == '\0') {
        return Token(TokenType::END_OF_INPUT, "", line_, column_);
    }
    
    int start_line = line_;
    int start_column = column_;
    
    // Identifiers and keywords
    if (std::isalpha(CurrentChar()) || CurrentChar() == '_') {
        return ReadIdentifierOrKeyword();
    }
    
    // Numbers
    if (std::isdigit(CurrentChar())) {
        return ReadNumber();
    }
    
    // Strings
    if (CurrentChar() == '\'' || CurrentChar() == '"') {
        return ReadString();
    }
    
    // Operators and punctuation
    char c = CurrentChar();
    Advance();
    
    switch (c) {
        case ',': return Token(TokenType::COMMA, ",", start_line, start_column);
        case ';': return Token(TokenType::SEMICOLON, ";", start_line, start_column);
        case '(': return Token(TokenType::LPAREN, "(", start_line, start_column);
        case ')': return Token(TokenType::RPAREN, ")", start_line, start_column);
        case '*': return Token(TokenType::STAR, "*", start_line, start_column);
        case '.': return Token(TokenType::DOT, ".", start_line, start_column);
        case '=': return Token(TokenType::EQUAL, "=", start_line, start_column);
        case '<':
            if (CurrentChar() == '=') {
                Advance();
                return Token(TokenType::LESS_THAN_OR_EQUAL, "<=", start_line, start_column);
            }
            if (CurrentChar() == '>') {
                Advance();
                return Token(TokenType::NOT_EQUAL, "<>", start_line, start_column);
            }
            return Token(TokenType::LESS_THAN, "<", start_line, start_column);
        case '>':
            if (CurrentChar() == '=') {
                Advance();
                return Token(TokenType::GREATER_THAN_OR_EQUAL, ">=", start_line, start_column);
            }
            return Token(TokenType::GREATER_THAN, ">", start_line, start_column);
        case '!':
            if (CurrentChar() == '=') {
                Advance();
                return Token(TokenType::NOT_EQUAL, "!=", start_line, start_column);
            }
            return Token(TokenType::UNKNOWN, "!", start_line, start_column);
        default:
            return Token(TokenType::UNKNOWN, std::string(1, c), start_line, start_column);
    }
}

// ============================================================================
// Parser Implementation
// ============================================================================

SQLParser::SQLParser(const std::string& sql)
    : tokenizer_(sql) {
    Advance();
}

void SQLParser::Advance() {
    current_token_ = tokenizer_.NextToken();
}

bool SQLParser::Check(TokenType type) {
    return current_token_.type == type;
}

bool SQLParser::Match(TokenType type) {
    if (Check(type)) {
        Advance();
        return true;
    }
    return false;
}

void SQLParser::Expect(TokenType type, const std::string& context) {
    if (!Check(type)) {
        throw ParseException("Expected " + context, 
                           current_token_.line, current_token_.column);
    }
    Advance();
}

std::unique_ptr<Statement> SQLParser::Parse() {
    return ParseStatement();
}

std::unique_ptr<Statement> SQLParser::ParseStatement() {
    auto stmt = std::make_unique<Statement>();
    
    if (Match(TokenType::EXPLAIN)) {
        Expect(TokenType::SELECT, "SELECT after EXPLAIN");
        auto select = ParseSelectStatement(true);
        stmt->type = StatementType::SELECT;
        stmt->data = std::move(select);
    }
    else if (Match(TokenType::SELECT)) {
        auto select = ParseSelectStatement(false);
        stmt->type = StatementType::SELECT;
        stmt->data = std::move(select);
    }
    else if (Match(TokenType::INSERT)) {
        auto insert = ParseInsertStatement();
        stmt->type = StatementType::INSERT;
        stmt->data = std::move(insert);
    }
    else if (Match(TokenType::CREATE)) {
        if (Match(TokenType::TABLE)) {
            auto create = ParseCreateTableStatement();
            stmt->type = StatementType::CREATE_TABLE;
            stmt->data = std::move(create);
        }
        else if (Match(TokenType::INDEX)) {
            auto create = ParseCreateIndexStatement();
            stmt->type = StatementType::CREATE_INDEX;
            stmt->data = std::move(create);
        }
        else {
            throw ParseException("Expected TABLE or INDEX after CREATE",
                               current_token_.line, current_token_.column);
        }
    }
    else if (Match(TokenType::DELETE)) {
        auto del = ParseDeleteStatement();
        stmt->type = StatementType::DELETE;
        stmt->data = std::move(del);
    }
    else if (Match(TokenType::UPDATE)) {
        auto upd = ParseUpdateStatement();
        stmt->type = StatementType::UPDATE;
        stmt->data = std::move(upd);
    }
    else {
        throw ParseException("Unknown statement type",
                           current_token_.line, current_token_.column);
    }
    
    // Parse GROUP BY
    if (Match(TokenType::GROUP)) {
        Expect(TokenType::BY, "BY after GROUP");
        do {
            if (!Check(TokenType::IDENTIFIER)) {
                throw ParseException("Expected column name in GROUP BY", 
                                   current_token_.line, current_token_.column);
            }
            stmt->group_by.push_back(current_token_.value);
            Advance();
        } while (Match(TokenType::COMMA));
        
        // Parse HAVING
        if (Match(TokenType::HAVING)) {
            stmt->having = ParseExpression();
        }
    }
    
    // Parse ORDER BY
    if (Match(TokenType::ORDER)) {
        Expect(TokenType::BY, "BY after ORDER");
        do {
            if (!Check(TokenType::IDENTIFIER)) {
                throw ParseException("Expected column name in ORDER BY", 
                                   current_token_.line, current_token_.column);
            }
            std::string col = current_token_.value;
            Advance();
            
            bool asc = true;
            if (Match(TokenType::DESC)) {
                asc = false;
            } else if (Match(TokenType::ASC)) {
                asc = true;
            }
            
            stmt->order_by.push_back({col, asc});
        } while (Match(TokenType::COMMA));
    }
    
    // Parse LIMIT
    if (Match(TokenType::LIMIT)) {
        if (!Check(TokenType::INTEGER_LITERAL)) {
            throw ParseException("Expected integer for LIMIT", 
                               current_token_.line, current_token_.column);
        }
        stmt->limit = std::stoi(current_token_.value);
        Advance();
    }

    // Optional semicolon
    Match(TokenType::SEMICOLON);
    
    return stmt;
}

std::unique_ptr<SelectStmt> SQLParser::ParseSelectStatement(bool is_explain) {
    auto stmt = std::make_unique<SelectStmt>();
    stmt->is_explain = is_explain;
    
    // Parse column list
    if (Match(TokenType::STAR)) {
        // SELECT *
    } else {
        stmt->columns = ParseColumnList();
    }
    
    // FROM clause
    Expect(TokenType::FROM, "FROM");
    
    // Parse table list
    do {
        if (!Check(TokenType::IDENTIFIER)) {
            throw ParseException("Expected table name",
                               current_token_.line, current_token_.column);
        }
        std::string table_name = current_token_.value;
        Advance();
        
        // Optional alias (AS alias or just alias)
        // Simplified: ignoring aliases for now to keep it simple
        
        stmt->tables.push_back(table_name);
        
        // Support explicit JOIN syntax? 
        // For now, only implicit joins via comma (SELECT * FROM t1, t2)
        // Explicit JOIN syntax would go here
    } while (Match(TokenType::COMMA));
    
    // Optional WHERE clause
    if (Match(TokenType::WHERE)) {
        stmt->where_clause = ParseExpression();
    }
    
    return stmt;
}

std::unique_ptr<InsertStmt> SQLParser::ParseInsertStatement() {
    auto stmt = std::make_unique<InsertStmt>();
    
    Expect(TokenType::INTO, "INTO");
    
    if (!Check(TokenType::IDENTIFIER)) {
        throw ParseException("Expected table name",
                           current_token_.line, current_token_.column);
    }
    stmt->table_name = current_token_.value;
    Advance();
    
    // Optional column list
    if (Match(TokenType::LPAREN)) {
        stmt->columns = ParseColumnList();
        Expect(TokenType::RPAREN, ")");
    }
    
    Expect(TokenType::VALUES, "VALUES");
    Expect(TokenType::LPAREN, "(");
    stmt->values = ParseValueList();
    Expect(TokenType::RPAREN, ")");
    
    return stmt;
}

std::unique_ptr<CreateTableStmt> SQLParser::ParseCreateTableStatement() {
    auto stmt = std::make_unique<CreateTableStmt>();
    
    if (!Check(TokenType::IDENTIFIER)) {
        throw ParseException("Expected table name",
                           current_token_.line, current_token_.column);
    }
    stmt->table_name = current_token_.value;
    Advance();
    
    Expect(TokenType::LPAREN, "(");
    
    do {
        stmt->columns.push_back(ParseColumnDef());
    } while (Match(TokenType::COMMA));
    
    Expect(TokenType::RPAREN, ")");
    
    return stmt;
}

std::unique_ptr<CreateIndexStmt> SQLParser::ParseCreateIndexStatement() {
    auto stmt = std::make_unique<CreateIndexStmt>();
    
    if (!Check(TokenType::IDENTIFIER)) {
        throw ParseException("Expected index name",
                           current_token_.line, current_token_.column);
    }
    stmt->index_name = current_token_.value;
    Advance();
    
    Expect(TokenType::ON, "ON");
    
    if (!Check(TokenType::IDENTIFIER)) {
        throw ParseException("Expected table name",
                           current_token_.line, current_token_.column);
    }
    stmt->table_name = current_token_.value;
    Advance();
    
    Expect(TokenType::LPAREN, "(");
    stmt->columns = ParseColumnList();
    Expect(TokenType::RPAREN, ")");
    
    return stmt;
}

std::unique_ptr<DeleteStmt> SQLParser::ParseDeleteStatement() {
    auto stmt = std::make_unique<DeleteStmt>();
    
    Expect(TokenType::FROM, "FROM");
    
    if (!Check(TokenType::IDENTIFIER)) {
        throw ParseException("Expected table name",
                           current_token_.line, current_token_.column);
    }
    stmt->table_name = current_token_.value;
    Advance();
    
    // Optional WHERE clause
    if (Match(TokenType::WHERE)) {
        stmt->where_clause = ParseExpression();
    }
    
    return stmt;
}

std::unique_ptr<UpdateStmt> SQLParser::ParseUpdateStatement() {
    auto stmt = std::make_unique<UpdateStmt>();
    
    if (!Check(TokenType::IDENTIFIER)) {
        throw ParseException("Expected table name",
                           current_token_.line, current_token_.column);
    }
    stmt->table_name = current_token_.value;
    Advance();
    
    Expect(TokenType::SET, "SET");
    
    // Parse SET clauses: column = value, column = value, ...
    do {
        SetClause clause;
        
        if (!Check(TokenType::IDENTIFIER)) {
            throw ParseException("Expected column name",
                               current_token_.line, current_token_.column);
        }
        clause.column_name = current_token_.value;
        Advance();
        
        Expect(TokenType::EQUAL, "=");
        
        // Parse value
        if (Check(TokenType::INTEGER_LITERAL)) {
            clause.value = Value(std::stoi(current_token_.value));
            Advance();
        }
        else if (Check(TokenType::FLOAT_LITERAL)) {
            clause.value = Value(std::stod(current_token_.value));
            Advance();
        }
        else if (Check(TokenType::STRING_LITERAL)) {
            clause.value = Value(current_token_.value);
            Advance();
        }
        else if (Match(TokenType::NULL_TOKEN)) {
            clause.value = Value();
        }
        else {
            throw ParseException("Expected value in SET clause",
                               current_token_.line, current_token_.column);
        }
        
        stmt->set_clauses.push_back(std::move(clause));
    } while (Match(TokenType::COMMA));
    
    // Optional WHERE clause
    if (Match(TokenType::WHERE)) {
        stmt->where_clause = ParseExpression();
    }
    
    return stmt;
}

std::vector<std::string> SQLParser::ParseColumnList() {
    std::vector<std::string> columns;
    
    do {
        if (!Check(TokenType::IDENTIFIER)) {
            throw ParseException("Expected column name",
                               current_token_.line, current_token_.column);
        }
        columns.push_back(current_token_.value);
        Advance();
    } while (Match(TokenType::COMMA));
    
    return columns;
}

std::vector<Value> SQLParser::ParseValueList() {
    std::vector<Value> values;
    
    do {
        if (Check(TokenType::INTEGER_LITERAL)) {
            values.push_back(Value(std::stoi(current_token_.value)));
            Advance();
        }
        else if (Check(TokenType::FLOAT_LITERAL)) {
            values.push_back(Value(std::stod(current_token_.value)));
            Advance();
        }
        else if (Check(TokenType::STRING_LITERAL)) {
            values.push_back(Value(current_token_.value));
            Advance();
        }
        else if (Match(TokenType::NULL_TOKEN)) {
            values.push_back(Value());
        }
        else {
            throw ParseException("Expected value",
                               current_token_.line, current_token_.column);
        }
    } while (Match(TokenType::COMMA));
    
    return values;
}

ColumnDef SQLParser::ParseColumnDef() {
    ColumnDef def;
    
    if (!Check(TokenType::IDENTIFIER)) {
        throw ParseException("Expected column name",
                           current_token_.line, current_token_.column);
    }
    def.name = current_token_.value;
    Advance();
    
    def.type = ParseDataType(&def.length);
    
    // Optional modifiers
    while (true) {
        if (Match(TokenType::NOT)) {
            Expect(TokenType::NULL_TOKEN, "NULL");
            def.nullable = false;
        }
        else if (Match(TokenType::PRIMARY)) {
            Expect(TokenType::KEY, "KEY");
            def.primary_key = true;
        }
        else {
            break;
        }
    }
    
    return def;
}

DataType SQLParser::ParseDataType(uint32_t* length) {
    *length = 0;
    DataType type;
    
    if (Match(TokenType::INT) || Match(TokenType::INTEGER)) {
        type = DataType::INTEGER;
    }
    else if (Match(TokenType::BIGINT)) {
        type = DataType::BIGINT;
    }
    else if (Match(TokenType::FLOAT)) {
        type = DataType::FLOAT;
    }
    else if (Match(TokenType::DOUBLE)) {
        type = DataType::DOUBLE;
    }
    else if (Match(TokenType::BOOLEAN)) {
        type = DataType::BOOLEAN;
    }
    else if (Match(TokenType::VARCHAR)) {
        type = DataType::VARCHAR;
        if (Match(TokenType::LPAREN)) {
            if (Check(TokenType::INTEGER_LITERAL)) {
                *length = std::stoul(current_token_.value);
                Advance();
            }
            Expect(TokenType::RPAREN, ")");
        }
    }
    else if (Match(TokenType::CHAR)) {
        type = DataType::CHAR;
        if (Match(TokenType::LPAREN)) {
            if (Check(TokenType::INTEGER_LITERAL)) {
                *length = std::stoul(current_token_.value);
                Advance();
            }
            Expect(TokenType::RPAREN, ")");
        }
    }
    else {
        throw ParseException("Expected data type",
                           current_token_.line, current_token_.column);
    }
    
    return type;
}

// ============================================================================
// Expression Parsing
// ============================================================================

std::unique_ptr<Expression> SQLParser::ParseExpression() {
    return ParseOrExpression();
}

std::unique_ptr<Expression> SQLParser::ParseOrExpression() {
    auto left = ParseAndExpression();
    
    while (Match(TokenType::OR)) {
        auto right = ParseAndExpression();
        
        auto expr = std::make_unique<Expression>();
        expr->type = ExpressionType::OR;
        auto orExpr = std::make_unique<OrExpr>();
        orExpr->left = std::move(left);
        orExpr->right = std::move(right);
        expr->data = std::move(orExpr);
        
        left = std::move(expr);
    }
    
    return left;
}

std::unique_ptr<Expression> SQLParser::ParseAndExpression() {
    auto left = ParseComparisonExpression();
    
    while (Match(TokenType::AND)) {
        auto right = ParseComparisonExpression();
        
        auto expr = std::make_unique<Expression>();
        expr->type = ExpressionType::AND;
        auto andExpr = std::make_unique<AndExpr>();
        andExpr->left = std::move(left);
        andExpr->right = std::move(right);
        expr->data = std::move(andExpr);
        
        left = std::move(expr);
    }
    
    return left;
}

std::unique_ptr<Expression> SQLParser::ParseComparisonExpression() {
    auto left = ParsePrimaryExpression();
    
    if (Check(TokenType::EQUAL) || Check(TokenType::NOT_EQUAL) ||
        Check(TokenType::LESS_THAN) || Check(TokenType::LESS_THAN_OR_EQUAL) ||
        Check(TokenType::GREATER_THAN) || Check(TokenType::GREATER_THAN_OR_EQUAL)) {
        
        ComparisonOp op = TokenToComparisonOp(current_token_.type);
        Advance();
        
        auto right = ParsePrimaryExpression();
        
        return Expression::MakeComparison(std::move(left), op, std::move(right));
    }
    else if (Match(TokenType::IS)) {
        if (Match(TokenType::NOT)) {
            Expect(TokenType::NULL_TOKEN, "NULL");
            // IS NOT NULL -> unary comparison
            return Expression::MakeComparison(std::move(left), ComparisonOp::IS_NOT_NULL, 
                                            Expression::MakeConstant(Value()));
        } else {
            Expect(TokenType::NULL_TOKEN, "NULL");
            // IS NULL -> unary comparison
            return Expression::MakeComparison(std::move(left), ComparisonOp::IS_NULL, 
                                            Expression::MakeConstant(Value()));
        }
    }
    else if (Match(TokenType::BETWEEN)) {
        // x BETWEEN a AND b -> (x >= a) AND (x <= b)
        auto low = ParsePrimaryExpression();
        Expect(TokenType::AND, "AND");
        auto high = ParsePrimaryExpression();
        
        // Clone left expression (x) because we use it twice
        auto left_clone = left->Clone();
        
        auto ge = Expression::MakeComparison(std::move(left), ComparisonOp::GREATER_THAN_OR_EQUAL, std::move(low));
        auto le = Expression::MakeComparison(std::move(left_clone), ComparisonOp::LESS_THAN_OR_EQUAL, std::move(high));
        
        auto expr = std::make_unique<Expression>();
        expr->type = ExpressionType::AND;
        auto andExpr = std::make_unique<AndExpr>();
        andExpr->left = std::move(ge);
        andExpr->right = std::move(le);
        expr->data = std::move(andExpr);
        return expr;
    }
    else if (Match(TokenType::IN)) {
        // x IN (a, b, c) -> (x = a) OR (x = b) OR (x = c)
        Expect(TokenType::LPAREN, "(");
        
        std::unique_ptr<Expression> result = nullptr;
        
        do {
            // Need to parse a generic expression or just a value/constant?
            // Simplification: only values for now, but parser design allows expressions if we wanted
            // However, IN typically takes values. But ParsePrimary handles constants.
            
            // We need to clone 'left' for each comparison except the last one?
            // Actually, we use 'left' in each comparison.
            
            auto val = ParsePrimaryExpression();
            auto left_clone = left->Clone();
            
            auto eq = Expression::MakeComparison(std::move(left_clone), ComparisonOp::EQUAL, std::move(val));
            
            if (result == nullptr) {
                result = std::move(eq);
            } else {
                auto expr = std::make_unique<Expression>();
                expr->type = ExpressionType::OR;
                auto orExpr = std::make_unique<OrExpr>();
                orExpr->left = std::move(result);
                orExpr->right = std::move(eq);
                expr->data = std::move(orExpr);
                result = std::move(expr);
            }
        } while (Match(TokenType::COMMA));
        
        Expect(TokenType::RPAREN, ")");
        return result;
    }
    else if (Match(TokenType::LIKE)) {
        // x LIKE pattern
        // Pattern should be a string literal
        if (!Check(TokenType::STRING_LITERAL)) {
             throw ParseException("Expected string literal for LIKE pattern",
                                current_token_.line, current_token_.column);
        }
        auto pattern = ParsePrimaryExpression(); // Will consume the string literal
        return Expression::MakeComparison(std::move(left), ComparisonOp::LIKE, std::move(pattern));
    }
    
    return left;
}

std::unique_ptr<Expression> SQLParser::ParsePrimaryExpression() {
    if (Match(TokenType::LPAREN)) {
        auto expr = ParseExpression();
        Expect(TokenType::RPAREN, ")");
        return expr;
    }
    
    if (Check(TokenType::IDENTIFIER)) {
        std::string name = current_token_.value;
        Advance();
        
        if (Match(TokenType::DOT)) {
            // table.column
            if (!Check(TokenType::IDENTIFIER)) {
                throw ParseException("Expected column name after '.'",
                                   current_token_.line, current_token_.column);
            }
            std::string column = current_token_.value;
            Advance();
            return Expression::MakeColumnRef(name, column);
        }
        
        return Expression::MakeColumnRef("", name);
    }
    
    if (Check(TokenType::INTEGER_LITERAL)) {
        Value val(std::stoi(current_token_.value));
        Advance();
        return Expression::MakeConstant(val);
    }
    
    if (Check(TokenType::FLOAT_LITERAL)) {
        Value val(std::stod(current_token_.value));
        Advance();
        return Expression::MakeConstant(val);
    }
    
    if (Check(TokenType::STRING_LITERAL)) {
        Value val(current_token_.value);
        Advance();
        return Expression::MakeConstant(val);
    }
    
    throw ParseException("Expected expression",
                        current_token_.line, current_token_.column);
}

ComparisonOp SQLParser::TokenToComparisonOp(TokenType type) {
    switch (type) {
        case TokenType::EQUAL: return ComparisonOp::EQUAL;
        case TokenType::NOT_EQUAL: return ComparisonOp::NOT_EQUAL;
        case TokenType::LESS_THAN: return ComparisonOp::LESS_THAN;
        case TokenType::LESS_THAN_OR_EQUAL: return ComparisonOp::LESS_THAN_OR_EQUAL;
        case TokenType::GREATER_THAN: return ComparisonOp::GREATER_THAN;
        case TokenType::GREATER_THAN_OR_EQUAL: return ComparisonOp::GREATER_THAN_OR_EQUAL;
        default: return ComparisonOp::EQUAL;
    }
}

}  // namespace minidb
