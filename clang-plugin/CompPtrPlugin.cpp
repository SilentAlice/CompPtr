/*
 * CompPtrPlugin.cpp - Clang plugin for comp_ptr keyword
 * 
 * This plugin works by:
 * 1. Injecting a typedef with an annotation attribute
 * 2. The LLVM plugin recognizes this annotation and transforms the IR
 * 
 * Usage: clang -fplugin=libCompPtrClangPlugin.so -Xclang -plugin-arg-comp-ptr \
 *              -Xclang base=0x100000000 test.c
 */

#include "clang/Frontend/FrontendPluginRegistry.h"
#include "clang/AST/ASTConsumer.h"
#include "clang/AST/ASTContext.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Sema/Sema.h"
#include "clang/Lex/Preprocessor.h"
#include "clang/Lex/Pragma.h"
#include "llvm/Support/raw_ostream.h"

using namespace clang;

namespace {

// Global BASE address (can be set via plugin argument)
static uint64_t g_BaseAddr = 0x100000000ULL;

/*
 * Pragma handler: #pragma comp_ptr base=0x100000000
 */
class CompPtrPragmaHandler : public PragmaHandler {
public:
    CompPtrPragmaHandler() : PragmaHandler("comp_ptr") {}
    
    void HandlePragma(Preprocessor &PP, PragmaIntroducer Introducer,
                      Token &PragmaTok) override {
        llvm::errs() << "[CompPtr] Processing #pragma comp_ptr\n";
        
        Token Tok;
        PP.Lex(Tok);
        
        if (Tok.is(tok::identifier)) {
            StringRef Name = Tok.getIdentifierInfo()->getName();
            if (Name == "base") {
                PP.Lex(Tok); // consume '=' if present
                if (Tok.is(tok::equal))
                    PP.Lex(Tok);
                    
                if (Tok.is(tok::numeric_constant)) {
                    StringRef Val(Tok.getLiteralData(), Tok.getLength());
                    // Parse the value
                    uint64_t NewBase;
                    if (!Val.starts_with("0x")) {
                        Val.getAsInteger(0, NewBase);
                    } else {
                        Val.getAsInteger(16, NewBase);
                    }
                    g_BaseAddr = NewBase;
                    llvm::errs() << "[CompPtr] BASE address set to 0x"
                                << llvm::format_hex(g_BaseAddr, 16) << "\n";
                }
            }
        }
        
        // Consume until end of pragma
        while (Tok.isNot(tok::eod) && Tok.isNot(tok::eof)) {
            PP.Lex(Tok);
        }
    }
};

/*
 * AST Consumer - performs semantic analysis on comp_ptr operations
 */
class CompPtrASTConsumer : public ASTConsumer {
public:
    CompPtrASTConsumer(CompilerInstance &CI) : CI(CI) {}
    
    void HandleTranslationUnit(ASTContext &Context) override {
        // Traverse the AST to check comp_ptr usage
        TranslationUnitDecl *TU = Context.getTranslationUnitDecl();
        CheckCompPtrUsage(TU);
    }
    
private:
    CompilerInstance &CI;
    
    void CheckCompPtrUsage(DeclContext *DC) {
        for (auto *D : DC->decls()) {
            // Check for comp_ptr typed variables
            if (auto *VD = dyn_cast<VarDecl>(D)) {
                QualType T = VD->getType();
                if (IsCompPtrType(T)) {
                    llvm::errs() << "[CompPtr] Found comp_ptr variable: "
                                << VD->getName() << "\n";
                }
            }
            
            // Recurse into namespaces, classes, etc.
            if (auto *NestedDC = dyn_cast<DeclContext>(D)) {
                CheckCompPtrUsage(NestedDC);
            }
        }
    }
    
    bool IsCompPtrType(QualType T) {
        // Check if type has comp_ptr annotation
        if (auto *TD = T->getAs<TypedefType>()) {
            if (TypedefNameDecl *TND = TD->getDecl()) {
                for (auto *Attr : TND->attrs()) {
                    if (auto *AA = dyn_cast<AnnotateAttr>(Attr)) {
                        if (AA->getAnnotation() == "comp_ptr") {
                            return true;
                        }
                    }
                }
            }
        }
        return false;
    }
};

/*
 * Main plugin action
 */
class CompPtrPluginAction : public PluginASTAction {
public:
    CompPtrPluginAction() = default;
    
    std::unique_ptr<ASTConsumer> CreateASTConsumer(CompilerInstance &CI,
                                                   StringRef InFile) override {
        // Register pragma handler
        CI.getPreprocessor().AddPragmaHandler("comp_ptr",
            new CompPtrPragmaHandler());
        
        // Inject comp_ptr typedef with annotation
        InjectCompPtrTypedef(CI);
        
        return std::make_unique<CompPtrASTConsumer>(CI);
    }
    
    bool ParseArgs(const CompilerInstance &CI,
                   const std::vector<std::string> &args) override {
        for (const auto &arg : args) {
            if (StringRef(arg).starts_with("base=")) {
                StringRef val = arg.substr(5);
                val.getAsInteger(0, g_BaseAddr);
                llvm::errs() << "[CompPtr] BASE address set via arg to 0x"
                            << llvm::format_hex(g_BaseAddr, 16) << "\n";
            } else if (arg == "help") {
                llvm::errs() << "CompPtr Plugin Options:\n"
                            << "  base=<addr>  - Set BASE address for compression\n"
                            << "  help         - Show this help\n";
            }
        }
        return true;
    }
    
    PluginASTAction::ActionType getActionType() override {
        return AddBeforeMainAction;
    }

private:
    void InjectCompPtrTypedef(CompilerInstance &CI) {
        // Inject the comp_ptr typedef with annotation
        // The annotation "comp_ptr" will be preserved in LLVM IR
        std::string InjectCode = R"(
#ifndef __COMP_PTR_DEFINED
#define __COMP_PTR_DEFINED
/* Compressed pointer type - 32-bit storage, 64-bit address */
typedef unsigned int __attribute__((annotate("comp_ptr"))) comp_ptr;
#endif
)";
        
        std::string Predefines = CI.getPreprocessor().getPredefines();
        Predefines += "\n" + InjectCode;
        CI.getPreprocessor().setPredefines(Predefines);
        
        llvm::errs() << "[CompPtr] Injected comp_ptr typedef\n";
    }
};

} // anonymous namespace

// Register the plugin
static FrontendPluginRegistry::Add<CompPtrPluginAction> 
    X("comp-ptr", "Compressed pointer support (comp_ptr keyword)");
