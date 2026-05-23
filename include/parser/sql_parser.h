#pragma once

#include "parser/ast.h"
#include <string>
#include <vector>
#include <memory>
#include <stdexcept>

namespace minidb {

// ============================================================================
// Token Types
// ============================================================================

enum class TokenType {
    // Keywords
    SELECT, FROM, WHERE, INSERT, INTO, VALUES, CREATE, TABLE, INDEX, ON,
    AND, OR, NOT, NULL_TOKEN, PRIMARY, KEY, EXPLAIN,
    DELETE, UPDATE, SET, BETWEEN, IN, LIKE, IS,  // New keywords
    GROUP, BY, HAVING, ORDER, ASC, DESC, LIMIT,
    COUNT, SUM, AVG, MIN, MAX,
    
    // Types
    INT, INTEGER, BIGINT, FLOAT, DOUBLE, VARCHAR, CHAR, BOOLEAN,
    
    // Operators
    EQUAL, NOT_EQUAL, LESS_THAN, LESS_THAN_OR_EQUAL, 
    GREATER_THAN, GREATER_THAN_OR_EQUAL,
    
    // Punctuation
    COMMA, SEMICOLON, LPAREN, RPAREN, STAR, DOT,
    
    // Literals
    IDENTIFIER, STRING_LITERAL, INTEGER_LITERAL, FLOAT_LITERAL,
    
    // Special
    END_OF_INPUT, UNKNOWN
};

struct Token {
    TokenType type;
    std::string value;
    int line;
    int column;
    
    Token() : type(TokenType::UNKNOWN), line(0), column(0) {}
    Token(TokenType t, std::string v, int l, int c)
        : type(t), value(std::move(v)), line(l), column(c) {}
};

// ============================================================================
// Tokenizer (Lexer)
// ============================================================================

class Tokenizer {
public:
    explicit Tokenizer(const std::string& input);
    
    Token NextToken();
    Token PeekToken();
    bool HasMoreTokens() const;
    
private:
    std::string input_;
    size_t pos_;
    int line_;
    int column_;
    Token peeked_token_;
    bool has_peeked_;
    
    char CurrentChar() const;
    char PeekChar() const;
    void Advance();
    void SkipWhitespace();
    void SkipComment();
    
    Token ReadIdentifierOrKeyword();
    Token ReadNumber();
    Token ReadString();
    Token ReadOperator();
    
    static TokenType GetKeywordType(const std::string& word);
};

// ============================================================================
// Parser
// ============================================================================

class ParseException : public std::runtime_error {
public:
    ParseException(const std::string& msg, int line, int column)
        : std::runtime_error(msg + " at line " + std::to_string(line) + 
                            ", column " + std::to_string(column))
        , line_(line), column_(column) {}
    
    int GetLine() const { return line_; }
    int GetColumn() const { return column_; }

private:
    int line_;
    int column_;
};

/**
 * @brief SQL Parser
 * 
 * Recursive descent parser for SQL subset:
 * - SELECT columns FROM table [WHERE condition]
 * - INSERT INTO table [(columns)] VALUES (values)
 * - DELETE FROM table [WHERE condition]
 * - UPDATE table SET col=val [WHERE condition]
 * - CREATE TABLE name (column_defs)
 * - CREATE INDEX name ON table (columns)
 * - EXPLAIN SELECT ...
 */
class SQLParser {
public:
    explicit SQLParser(const std::string& sql);
    
    /**
     * Parse the SQL statement
     * @return Parsed statement
     * @throws ParseException on syntax error
     */
    std::unique_ptr<Statement> Parse();

private:
    Tokenizer tokenizer_;
    Token current_token_;
    
    // Token management
    void Advance();
    void Expect(TokenType type, const std::string& context);
    bool Match(TokenType type);
    bool Check(TokenType type);
    
    // Statement parsing
    std::unique_ptr<Statement> ParseStatement();
    std::unique_ptr<SelectStmt> ParseSelectStatement(bool is_explain = false);
    std::unique_ptr<InsertStmt> ParseInsertStatement();
    std::unique_ptr<DeleteStmt> ParseDeleteStatement();
    std::unique_ptr<UpdateStmt> ParseUpdateStatement();
    std::unique_ptr<CreateTableStmt> ParseCreateTableStatement();
    std::unique_ptr<CreateIndexStmt> ParseCreateIndexStatement();
    
    // Expression parsing
    std::unique_ptr<Expression> ParseExpression();
    std::unique_ptr<Expression> ParseOrExpression();
    std::unique_ptr<Expression> ParseAndExpression();
    std::unique_ptr<Expression> ParseComparisonExpression();
    std::unique_ptr<Expression> ParsePrimaryExpression();
    
    // Helper methods
    std::vector<std::string> ParseColumnList();
    std::vector<Value> ParseValueList();
    ColumnDef ParseColumnDef();
    DataType ParseDataType(uint32_t* length);
    ComparisonOp TokenToComparisonOp(TokenType type);
};

}  // namespace minidb
