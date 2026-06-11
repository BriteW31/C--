#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <map>
#include <cstdint>
#include <vector>

/** Prints an error to stderr with an "ERROR: " prefix, and newline suffix. Terminates the program with an error.
 *
 * @param message The error to print
 */
void formatError(const std::string & message)
{
    throw std::runtime_error(message);
}

enum TokenType {
    // Not a real token type we output: a unique value for initializing a TokenType when the
    // actual value is unknown
    NONE,
    DOTID,
    LABEL,
    ID,
    HEXINT,
    REG,
    ZREG,
    INT,
    COMMA,
    LBRACK,
    RBRACK,
    NEWLINE
};

struct Token
{
    TokenType type;
    std::string lexeme;
};

#define TOKEN_TYPE_READER(t) if(s == #t) return t
TokenType stringToTokenType(const std::string & s)
{
    TOKEN_TYPE_READER(DOTID);
    TOKEN_TYPE_READER(LABEL);
    TOKEN_TYPE_READER(ID);
    TOKEN_TYPE_READER(HEXINT);
    TOKEN_TYPE_READER(REG);
    TOKEN_TYPE_READER(ZREG);
    TOKEN_TYPE_READER(INT);
    TOKEN_TYPE_READER(COMMA);
    TOKEN_TYPE_READER(LBRACK);
    TOKEN_TYPE_READER(RBRACK);
    TOKEN_TYPE_READER(NEWLINE);
    return NONE;
}
#undef TOKEN_TYPE_READER

#define TOKEN_TYPE_PRINTER(t) case t: return #t
std::string tokenTypeToString(const TokenType & t)
{
    switch (t) {
        TOKEN_TYPE_PRINTER(DOTID);
        TOKEN_TYPE_PRINTER(LABEL);
        TOKEN_TYPE_PRINTER(ID);
        TOKEN_TYPE_PRINTER(HEXINT);
        TOKEN_TYPE_PRINTER(REG);
        TOKEN_TYPE_PRINTER(ZREG);
        TOKEN_TYPE_PRINTER(INT);
        TOKEN_TYPE_PRINTER(COMMA);
        TOKEN_TYPE_PRINTER(LBRACK);
        TOKEN_TYPE_PRINTER(RBRACK);
        TOKEN_TYPE_PRINTER(NEWLINE);
        default:
            formatError("Unrecognized token type");
            return "";
    }
    return "NONE";
}
#undef TOKEN_TYPE_PRINTER

std::ostream & operator<<(std::ostream & out, const Token token)
{
    out << tokenTypeToString(token.type) << " " << token.lexeme;
    return out;
}

std::istream & operator>>(std::istream & in, Token& token)
{
    std::string tokenType;
    in >> tokenType;
    token.type = stringToTokenType(tokenType);
    if (token.type != NEWLINE) {
        in >> token.lexeme;
    } else {
        token.lexeme = "";
    }
    return in;
}

/** Takes a tokenization of an ARM64 assembly file as input, then outputs a list of parameters for compileLine,
 * replacing label uses with their respective addresses. Prints label addresses into standard out.
 *
 * If the file is not found, print an error and returns a non-0 value.
 *
 * @return 0 on success, non-0 on error
 */
int _main(int argc, char * argv[])
{
    if(argc > 2)
    {
        std::cerr << "Usage:" << std::endl
                  << "\ttokenasm [FILE]" << std::endl
                  << std::endl
                  << "If FILE is unspecified or if FILE is `-`, read the assembly from standard "
                  << "in. Otherwise, read the assembly from FILE." << std::endl;
        return 1;
    }

    std::ifstream fp;
    std::istream &in =
        (argc > 1 && std::string(argv[1]) != "-")
      ? [&]() -> std::istream& {
            fp.open(argv[1]);
            return fp;
        }()
      : std::cin;

    if(!fp && argc > 1)
    {
        formatError((std::stringstream() << "File '" << argv[1] << "' not found!").str());
        return 1;
    }
    Token currToken;
    std::vector<Token> tokens;
    while (!in.eof()) {
        in >> currToken;
        if (!in.fail()) tokens.push_back(currToken);
        
    }
    
    // -- YOUR CODE HERE --
    // group token separated by NEWLINE into lines
    std::vector<std::vector<Token>> lines;
    std::vector<Token> currLine;
    for (const Token& t : tokens) {
        if (t.type == NEWLINE) {
            lines.push_back(currLine);
            currLine.clear();
        } else {
            currLine.push_back(t);
        }
    }

    if (!currLine.empty()) {
        lines.push_back(currLine);
    }

    std::map<std::string, int64_t> symTable;
    int64_t pc = 0;

    // build symbol table
    for (const auto& line : lines) {
        bool hasInstruction = false;
        for (const Token& t : line) {
            if (t.type == LABEL) {
                if (hasInstruction) {
                    formatError("Label cannot appear after an instruction");
                }
                std::string name = t.lexeme;
                name.pop_back();
                if (symTable.find(name) != symTable.end()) {
                    formatError("Duplicate label: " + name);
                }
                symTable[name] = pc;
                std::cerr << name << " " << pc << "\n";    // output to stderr
            } else if (t.type == ID) {    // 4byte instruction
                hasInstruction = true;
                pc += 4;
                break;
            } else if (t.type == DOTID) { // 8byte instruction
                hasInstruction = true;
                // if (pc % 8 != 0) pc += (8 - (pc % 8));
                pc += 8;
                break;
            }
        }
    }

    // generate machine code
    pc = 0;
    for (const auto& line : lines) {
        std::vector<Token> args;
        std::string op = "";
        bool isDirective = false;

        for (const Token& tok : line) {
            if (tok.type == LABEL) continue; // skip labels
            
            if (op.empty()) {
                if (tok.type == ID) { op = tok.lexeme; }
                else if (tok.type == DOTID) { op = tok.lexeme; isDirective = true; }
                else formatError("Expected instruction or directive");
            } else {
                if (op == "b" && tok.type == DOTID && args.empty()) {
                    op += tok.lexeme; 
                } else if (tok.type != COMMA) args.push_back(tok);
            }
        }

        if (op.empty()) continue; // skip empty lines or lines with only labels

        // helper lambdas for parsing registers and numbers
        auto isReg = [](Token t) {
            if (t.type == REG || t.type == ZREG) return true;
            if (t.type == ID) {
                if (t.lexeme == "sp" || t.lexeme == "xzr") return true;
                if (t.lexeme.length() >= 2 && (t.lexeme[0] == 'x' || t.lexeme[0] == 'X')) {
                    for (size_t i = 1; i < t.lexeme.length(); ++i) {
                        if (t.lexeme[i] < '0' || t.lexeme[i] > '9') return false;
                    }
                    return true;
                }
            }
            return false;
        };

        auto parseReg = [](Token t) -> int {
            if (t.type == ZREG || t.lexeme == "xzr" || t.lexeme == "sp") return 31;
            if (t.type == REG || (t.type == ID && (t.lexeme[0] == 'x' || t.lexeme[0] == 'X'))) {
                try {
                    return std::stoi(t.lexeme.substr(1));
                } catch (...) { formatError("Invalid register parsing"); }
            }
            formatError("Expected register operand");
            return 0;
        };

        auto parseImm = [](Token t) -> int64_t {
            try {
                if (t.type == HEXINT) return std::stoll(t.lexeme, nullptr, 16);
                return std::stoll(t.lexeme);
            } catch (...) {
                formatError("Invalid immediate value");
                return 0;
            }
        };

        auto isNumericToken = [](Token t) {
            if (t.type == INT || t.type == HEXINT) return true;
            if (t.lexeme.length() > 0 && (t.lexeme[0] == '-' || (t.lexeme[0] >= '0' && t.lexeme[0] <= '9'))) return true;
            return false;
        };
        
        // handle .8byte directive
        if (isDirective) {
            if (op != ".8byte") formatError("Unknown directive: " + op);
            if (args.size() != 1) formatError("Invalid operands for .8byte");
            int64_t val = 0;
            
            if (isNumericToken(args[0])) {
                val = parseImm(args[0]);
            } else {
                if (symTable.find(args[0].lexeme) == symTable.end()) formatError("Label not found: " + args[0].lexeme);
                val = symTable[args[0].lexeme];
            }

            unsigned char b[8];
            for(int i = 0; i < 8; i++) b[i] = (val >> (i * 8)) & 0xFF;
            std::cout.write((char*)b, 8);
            pc += 8;
            continue;
        }

        // handle 32-bit instructions
        uint32_t instr = 0;

        if (op == "add" || op == "sub" || op == "adds" || op == "subs") {
            if (args.size() == 3 && isReg(args[0]) && isReg(args[1]) && isReg(args[2])) {
                int rd = parseReg(args[0]), rn = parseReg(args[1]), rm = parseReg(args[2]);
                uint32_t base = (op == "add") ? 0x8B000000 : (op == "sub") ? 0xCB000000 : (op == "adds") ? 0xAB000000 : 0xEB000000;
                instr = base | (rm << 16) | (rn << 5) | rd;
            } else if (args.size() == 3 && isReg(args[0]) && isReg(args[1]) && isNumericToken(args[2])) {
                int rd = parseReg(args[0]), rn = parseReg(args[1]);
                int64_t imm = parseImm(args[2]);
                if (imm < 0 || imm > 4095) formatError("Immediate out of bounds");
                uint32_t base = (op == "add") ? 0x91000000 : (op == "sub") ? 0xD1000000 : (op == "adds") ? 0xB1000000 : 0xF1000000;
                instr = base | (imm << 10) | (rn << 5) | rd;
            } else formatError("Invalid operands for " + op);

        } else if (op == "and" || op == "orr" || op == "eor" || op == "ands") {
            if (args.size() != 3) formatError("Invalid operands for " + op);
            int rd = parseReg(args[0]), rn = parseReg(args[1]), rm = parseReg(args[2]);
            uint32_t base = (op == "and") ? 0x8A000000 : (op == "orr") ? 0xAA000000 : (op == "eor") ? 0xCA000000 : 0xEA000000;
            instr = base | (rm << 16) | (rn << 5) | rd;

        } else if (op == "mul" || op == "sdiv" || op == "udiv") {
            if (args.size() != 3) formatError("Invalid operands for " + op);
            int rd = parseReg(args[0]), rn = parseReg(args[1]), rm = parseReg(args[2]);
            uint32_t base = (op == "mul") ? 0x9B007C00 : (op == "sdiv") ? 0x9AC00C00 : 0x9AC00800;
            instr = base | (rm << 16) | (rn << 5) | rd;

        } else if (op == "madd") {
            if (args.size() != 4) formatError("Invalid operands for " + op);
            int rd = parseReg(args[0]), rn = parseReg(args[1]), rm = parseReg(args[2]), ra = parseReg(args[3]);
            instr = 0x9B000000 | (rm << 16) | (ra << 10) | (rn << 5) | rd;

        } else if (op == "lsl" || op == "lsr" || op == "asr") {
            if (args.size() != 3) formatError("Invalid operands for " + op);
            int rd = parseReg(args[0]), rn = parseReg(args[1]);
            int64_t imm = parseImm(args[2]);
            if (imm < 0 || imm > 63) formatError("Shift out of bounds");
            if (op == "lsl") {
                int immr = (64 - imm) % 64;
                int imms = 63 - imm;
                instr = 0xD3400000 | (immr << 16) | (imms << 10) | (rn << 5) | rd;
            } else if (op == "lsr") {
                instr = 0xD3400000 | (imm << 16) | (63 << 10) | (rn << 5) | rd;
            } else {
                instr = 0x93400000 | (imm << 16) | (63 << 10) | (rn << 5) | rd;
            }

        } else if (op == "cmp") {
            if (args.size() != 2) formatError("Invalid operands for " + op);
            int rn = parseReg(args[0]);
            if (isReg(args[1])) {
                int rm = parseReg(args[1]);
                instr = 0xEB00001F | (rm << 16) | (rn << 5);
            } else {
                int64_t imm = parseImm(args[1]);
                if (imm < 0 || imm > 4095) formatError("Immediate out of bounds");
                instr = 0xF100001F | (imm << 10) | (rn << 5);
            }

        } else if (op == "ldur" || op == "stur") {
            if (args.size() != 4 || args[1].type != LBRACK || args.back().type != RBRACK) formatError("Invalid operands for memory access");
            int rt = parseReg(args[0]);
            int rn = parseReg(args[2]);
            int64_t imm = parseImm(args[3]);
            if (imm < -256 || imm > 255) formatError("Offset out of bounds");
            uint32_t base = (op == "ldur") ? 0xF8400000 : 0xF8000000;
            instr = base | ((imm & 0x1FF) << 12) | (rn << 5) | rt;
            
        } else if (op == "movz" || op == "movk") {
            if (args.size() < 2) formatError("Invalid operands for " + op);
            int rd = parseReg(args[0]);
            int64_t imm = parseImm(args[1]);
            int shift = 0;
            if (args.size() == 4 && args[2].lexeme == "lsl") shift = parseImm(args[3]);
            if (shift != 0 && shift != 16 && shift != 32 && shift != 48) formatError("Invalid shift alignment");
            uint32_t base = (op == "movz") ? 0xD2800000 : 0xF2800000;
            instr = base | ((shift / 16) << 21) | (imm << 5) | rd;

        } else if (op == "b" || op == "bl" || op.substr(0, 2) == "b.") {
            if (args.size() != 1) formatError("Invalid operands for " + op);

            // A numeric operand is a byte offset relative to the current instruction;
            // a label operand is substituted with its address, from which we derive the
            // relative byte offset (label address minus the current PC).
            int64_t offset = 0;
            if (isNumericToken(args[0])) {
                offset = parseImm(args[0]);
            } else {
                std::string targetLabel = args[0].lexeme;
                if (symTable.find(targetLabel) == symTable.end()) formatError("Label not found: " + targetLabel);
                offset = symTable[targetLabel] - pc;
            }

            if (offset % 4 != 0) formatError("Unaligned branch target");
            int64_t words = offset / 4;
            
            if (op == "b") {
                instr = 0x14000000 | (words & 0x03FFFFFF);
            } else if (op == "bl") {
                instr = 0x94000000 | (words & 0x03FFFFFF);
            } else {
                std::string condStr = op.substr(2);
                std::map<std::string, int> condMap = {
                    {"eq", 0}, {"ne", 1}, {"hs", 2}, {"lo", 3},
                    {"mi", 4}, {"pl", 5}, {"vs", 6}, {"vc", 7},
                    {"hi", 8}, {"ls", 9}, {"ge", 10}, {"lt", 11},
                    {"gt", 12}, {"le", 13}, {"al", 14}
                };
                if (condMap.find(condStr) == condMap.end()) formatError("Invalid condition code");
                int cond = condMap[condStr];
                instr = 0x54000000 | ((words & 0x7FFFF) << 5) | cond;
            }
            
        } else if (op == "cbz" || op == "cbnz") {
            int rt = parseReg(args[0]);

            // As with the other branches, a numeric operand is a byte offset relative to the
            // current instruction, while a label is converted to a relative offset.
            int64_t offset = 0;
            if (isNumericToken(args[1])) {
                offset = parseImm(args[1]);
            } else {
                std::string targetLabel = args[1].lexeme;
                if (symTable.find(targetLabel) == symTable.end()) formatError("Label not found: " + targetLabel);
                offset = symTable[targetLabel] - pc;
            }

            if (offset % 4 != 0) formatError("Unaligned branch target");
            int64_t words = offset / 4;
            uint32_t base = (op == "cbz") ? 0xB4000000 : 0xB5000000;
            instr = base | ((words & 0x7FFFF) << 5) | rt;
            
        } else if (op == "br" || op == "blr") {
            if (args.size() != 1) formatError("Invalid operands for " + op);
            int rn = parseReg(args[0]);
            instr = (op == "br") ? 0xD61F0000 | (rn << 5) : 0xD63F0000 | (rn << 5);
        } else if (op == "ret") {
            instr = 0xD65F03C0;
        } else {
            formatError("Unrecognized instruction opcode: " + op);
        }

        // output instruction as little-endian
        unsigned char b[4];
        for(int i = 0; i < 4; i++) b[i] = (instr >> (i * 8)) & 0xFF;
        std::cout.write((char*)b, 4);
        pc += 4;
    }
    
    return 0;
}


int main(int argc, char* argv[]) {
    try {
        _main(argc, argv);
        return 0;
    } catch (std::exception& e) {
        std::cerr << "ERROR: " << e.what() << "\n";
        return 1;
    }
}
