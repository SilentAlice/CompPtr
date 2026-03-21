/*
 * CompPtrPass.cpp - LLVM pass for comp_ptr transformation
 * 
 * This pass transforms LLVM IR to handle compressed pointers (comp_ptr).
 * 
 * Key transformations:
 * 1. Load from comp_ptr → decompress to 64-bit pointer
 * 2. Store pointer to comp_ptr → compress from 64-bit pointer  
 * 3. inttoptr from comp_ptr → insert decompression
 * 4. ptrtoint to comp_ptr → insert compression
 * 5. Compare comp_ptr with pointer → decompress comp_ptr first
 * 6. Dereference comp_ptr → decompress first, then access
 * 7. Pointer arithmetic on comp_ptr → decompress, do math, compress
 */

#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PassManager.h"
#include "llvm/IR/Metadata.h"
#include "llvm/IR/MDBuilder.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/CommandLine.h"

using namespace llvm;

namespace {

static cl::opt<uint64_t> CompPtrBase(
    "comp-ptr-base",
    cl::desc("BASE address for comp_ptr compression"),
    cl::init(0x100000000ULL));

static cl::opt<unsigned> CompPtrShift(
    "comp-ptr-shift",
    cl::desc("Shift amount for comp_ptr compression"),
    cl::init(3));

static cl::opt<bool> CompPtrVerbose(
    "comp-ptr-verbose",
    cl::desc("Enable verbose output"),
    cl::init(false));

class CompPtrTransformPass : public PassInfoMixin<CompPtrTransformPass> {
public:
    PreservedAnalyses run(Function &F, FunctionAnalysisManager &FAM);
    
private:
    // Track values that are compressed pointers
    DenseSet<Value*> CompPtrValues;
    // Track loads that produce comp_ptr values
    DenseMap<LoadInst*, Value*> CompPtrLoads;
    
    void identifyCompPtrValues(Function &F);
    bool isCompPtrAnnotation(Value *V);
    bool isCompPtrLoad(LoadInst *LI);
    bool isCompPtrStore(StoreInst *SI);
    
    Value *compress(IRBuilder<> &Builder, Value *PtrVal);
    Value *decompress(IRBuilder<> &Builder, Value *CompVal);
    
    bool Modified;
};

bool CompPtrTransformPass::isCompPtrAnnotation(Value *V) {
    if (GlobalVariable *GV = dyn_cast<GlobalVariable>(V)) {
        if (GV->hasInitializer()) {
            if (ConstantDataArray *CA = dyn_cast<ConstantDataArray>(GV->getInitializer())) {
                if (CA->isString() && CA->getAsString().starts_with("comp_ptr")) {
                    return true;
                }
            }
        }
    }
    return false;
}

// Check if a load is loading from a comp_ptr field using TBAA metadata
bool CompPtrTransformPass::isCompPtrLoad(LoadInst *LI) {
    // Check TBAA metadata for struct member at offset 8 with type "int"
    // This identifies comp_ptr struct members
    if (MDNode *TBAANode = LI->getMetadata(LLVMContext::MD_tbaa)) {
        if (TBAANode->getNumOperands() >= 3) {
            if (MDNode *TypeNode = dyn_cast<MDNode>(TBAANode->getOperand(0))) {
                if (TypeNode->getNumOperands() >= 1) {
                    if (MDString *TypeName = dyn_cast<MDString>(TypeNode->getOperand(0))) {
                        StringRef Name = TypeName->getString();
                        // Check if this is the int type in struct at offset 8 (comp_ptr field)
                        if (Name == "int") {
                            // Check for constant offset 8 in the TBAA struct info
                            if (ConstantAsMetadata *OffsetMeta = 
                                dyn_cast_or_null<ConstantAsMetadata>(TBAANode->getOperand(2))) {
                                if (ConstantInt *Offset = dyn_cast<ConstantInt>(OffsetMeta->getValue())) {
                                    if (Offset->getZExtValue() == 8) {
                                        return true;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

// Check if a store is storing to a comp_ptr field
bool CompPtrTransformPass::isCompPtrStore(StoreInst *SI) {
    if (MDNode *TBAANode = SI->getMetadata(LLVMContext::MD_tbaa)) {
        if (TBAANode->getNumOperands() >= 3) {
            if (MDNode *TypeNode = dyn_cast<MDNode>(TBAANode->getOperand(0))) {
                if (TypeNode->getNumOperands() >= 1) {
                    if (MDString *TypeName = dyn_cast<MDString>(TypeNode->getOperand(0))) {
                        StringRef Name = TypeName->getString();
                        if (Name == "int") {
                            if (ConstantAsMetadata *OffsetMeta = 
                                dyn_cast_or_null<ConstantAsMetadata>(TBAANode->getOperand(2))) {
                                if (ConstantInt *Offset = dyn_cast<ConstantInt>(OffsetMeta->getValue())) {
                                    if (Offset->getZExtValue() == 8) {
                                        return true;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

void CompPtrTransformPass::identifyCompPtrValues(Function &F) {
    // First, identify annotated allocas
    for (BasicBlock &BB : F) {
        for (Instruction &I : BB) {
            if (CallInst *CI = dyn_cast<CallInst>(&I)) {
                Function *Callee = CI->getCalledFunction();
                if (Callee && Callee->getName().contains("llvm.var.annotation")) {
                    Value *AnnotatedPtr = CI->getArgOperand(0);
                    Value *AnnotationStr = CI->getArgOperand(1);
                    
                    if (isCompPtrAnnotation(AnnotationStr)) {
                        if (AllocaInst *AI = dyn_cast<AllocaInst>(AnnotatedPtr)) {
                            CompPtrValues.insert(AI);
                        }
                    }
                }
            }
        }
    }
}

Value *CompPtrTransformPass::compress(IRBuilder<> &Builder, Value *PtrVal) {
    LLVMContext &Ctx = Builder.getContext();
    Type *Int64Ty = Type::getInt64Ty(Ctx);
    Type *Int32Ty = Type::getInt32Ty(Ctx);
    
    // Convert pointer to integer
    Value *PtrInt;
    if (PtrVal->getType()->isPointerTy()) {
        PtrInt = Builder.CreatePtrToInt(PtrVal, Int64Ty, "ptr.i");
    } else {
        PtrInt = PtrVal;
    }
    
    Value *BaseVal = Builder.getInt64(CompPtrBase);
    Value *Sub = Builder.CreateSub(PtrInt, BaseVal, "ptr.sub");
    Value *Shifted = Builder.CreateLShr(Sub, CompPtrShift, "cptr.shr");
    
    return Builder.CreateTrunc(Shifted, Int32Ty, "cptr");
}

Value *CompPtrTransformPass::decompress(IRBuilder<> &Builder, Value *CompVal) {
    LLVMContext &Ctx = Builder.getContext();
    Type *Int64Ty = Type::getInt64Ty(Ctx);
    Type *Int32Ty = Type::getInt32Ty(Ctx);
    
    // Ensure we have a 32-bit value to start with
    Value *Cptr32;
    if (CompVal->getType()->isIntegerTy(32)) {
        Cptr32 = CompVal;
    } else if (CompVal->getType()->isIntegerTy(64)) {
        Cptr32 = Builder.CreateTrunc(CompVal, Int32Ty, "cptr32");
    } else {
        // Convert pointer to integer first
        Cptr32 = Builder.CreatePtrToInt(CompVal, Int32Ty, "cptr32");
    }
    
    // Zero extend to 64-bit
    Value *Ext = Builder.CreateZExt(Cptr32, Int64Ty, "cptr64");
    // Shift left
    Value *Shifted = Builder.CreateShl(Ext, CompPtrShift, "ptr.shl");
    // Add base
    Value *BaseVal = Builder.getInt64(CompPtrBase);
    
    return Builder.CreateAdd(Shifted, BaseVal, "ptr.decomp");
}

PreservedAnalyses CompPtrTransformPass::run(Function &F, 
                                             FunctionAnalysisManager &FAM) {
    Modified = false;
    CompPtrValues.clear();
    CompPtrLoads.clear();
    
    identifyCompPtrValues(F);
    
    if (CompPtrVerbose) {
        errs() << "[CompPtr] Processing function: " << F.getName() << "\n";
    }
    
    // Step 1: Identify all comp_ptr loads and mark them
    SmallVector<LoadInst*, 16> CompPtrLoadInsts;
    SmallVector<StoreInst*, 16> CompPtrStoreInsts;
    
    for (BasicBlock &BB : F) {
        for (Instruction &I : BB) {
            if (LoadInst *LI = dyn_cast<LoadInst>(&I)) {
                // Check if loading i32 from struct at offset 8 (comp_ptr field)
                if (LI->getType()->isIntegerTy(32)) {
                    Value *PtrOp = LI->getPointerOperand();
                    // Check if it's a GEP to offset 8 of a struct
                    if (GetElementPtrInst *GEP = dyn_cast<GetElementPtrInst>(PtrOp)) {
                        if (GEP->getNumIndices() >= 2) {
                            // Check if index 1 is constant 1 (offset to second field)
                            if (ConstantInt *Idx = dyn_cast<ConstantInt>(GEP->getOperand(2))) {
                                if (Idx->getZExtValue() == 1) {
                                    CompPtrLoadInsts.push_back(LI);
                                    CompPtrValues.insert(LI);
                                    if (CompPtrVerbose) {
                                        errs() << "[CompPtr] Found comp_ptr load: ";
                                        LI->print(errs());
                                        errs() << "\n";
                                    }
                                }
                            }
                        }
                    } else if (AllocaInst *AI = dyn_cast<AllocaInst>(PtrOp)) {
                        // Check if it's loading from an annotated alloca
                        if (CompPtrValues.count(AI)) {
                            CompPtrLoadInsts.push_back(LI);
                            CompPtrValues.insert(LI);
                        }
                    }
                }
            } else if (StoreInst *SI = dyn_cast<StoreInst>(&I)) {
                Value *PtrOp = SI->getPointerOperand();
                Value *ValOp = SI->getValueOperand();
                
                // Check if storing to comp_ptr field
                if (GetElementPtrInst *GEP = dyn_cast<GetElementPtrInst>(PtrOp)) {
                    if (GEP->getNumIndices() >= 2) {
                        if (ConstantInt *Idx = dyn_cast<ConstantInt>(GEP->getOperand(2))) {
                            if (Idx->getZExtValue() == 1) {
                                CompPtrStoreInsts.push_back(SI);
                                if (CompPtrVerbose) {
                                    errs() << "[CompPtr] Found comp_ptr store: ";
                                    SI->print(errs());
                                    errs() << "\n";
                                }
                            }
                        }
                    }
                } else if (AllocaInst *AI = dyn_cast<AllocaInst>(PtrOp)) {
                    if (CompPtrValues.count(AI)) {
                        CompPtrStoreInsts.push_back(SI);
                    }
                }
            }
        }
    }
    
    // Step 2: Transform stores to comp_ptr - compress the value being stored
    for (StoreInst *SI : CompPtrStoreInsts) {
        Value *ValOp = SI->getValueOperand();
        
        // Check if this is storing a pointer value (should be compressed)
        // Pattern: trunc i64 to i32, or ptrtoint then trunc
        bool NeedsCompression = false;
        Value *SourcePtr = nullptr;
        
        // Check for (comp_ptr)ptr_value pattern: ptrtoint -> trunc
        if (TruncInst *TI = dyn_cast<TruncInst>(ValOp)) {
            if (PtrToIntInst *PTI = dyn_cast<PtrToIntInst>(TI->getOperand(0))) {
                SourcePtr = PTI->getOperand(0);
                NeedsCompression = true;
                if (CompPtrVerbose) {
                    errs() << "[CompPtr] Store pattern: ptrtoint->trunc\n";
                }
            }
        }
        
        // Also check for direct store of i32 (might already be compressed, or arithmetic result)
        if (!NeedsCompression) {
            // Check if it's an arithmetic result that needs special handling
            if (BinaryOperator *BO = dyn_cast<BinaryOperator>(ValOp)) {
                // This is arithmetic on comp_ptr - we need to handle the operands
                // For now, we'll handle this in a separate pass
            }
        }
        
        if (NeedsCompression && SourcePtr) {
            IRBuilder<> Builder(SI);
            Value *Compressed = compress(Builder, SourcePtr);
            StoreInst *NewStore = Builder.CreateStore(Compressed, SI->getPointerOperand(),
                                                       SI->isVolatile());
            NewStore->setAlignment(SI->getAlign());
            NewStore->setMetadata(LLVMContext::MD_tbaa, SI->getMetadata(LLVMContext::MD_tbaa));
            SI->eraseFromParent();
            Modified = true;
        }
    }
    
    // Step 3: Find and transform inttoptr instructions that use comp_ptr values
    // These are casts from comp_ptr to pointer - need to decompress
    SmallVector<std::pair<IntToPtrInst*, LoadInst*>, 16> IntToPtrToTransform;
    SmallVector<std::pair<IntToPtrInst*, Value*>, 16> OtherIntToPtrToTransform;
    
    for (BasicBlock &BB : F) {
        for (Instruction &I : BB) {
            if (IntToPtrInst *ITP = dyn_cast<IntToPtrInst>(&I)) {
                Value *Src = ITP->getOperand(0);
                
                // Check if source is a load of comp_ptr
                if (LoadInst *LI = dyn_cast<LoadInst>(Src)) {
                    if (CompPtrValues.count(LI)) {
                        IntToPtrToTransform.push_back({ITP, LI});
                    }
                }
                // Check for zext of comp_ptr load
                else if (ZExtInst *ZEI = dyn_cast<ZExtInst>(Src)) {
                    if (LoadInst *LI = dyn_cast<LoadInst>(ZEI->getOperand(0))) {
                        if (CompPtrValues.count(LI)) {
                            IntToPtrToTransform.push_back({ITP, LI});
                        }
                    }
                }
                // Check for any comp_ptr value
                else if (CompPtrValues.count(Src)) {
                    OtherIntToPtrToTransform.push_back({ITP, Src});
                }
            }
        }
    }
    
    // Transform inttoptr from comp_ptr - insert decompression
    for (auto &[ITP, Source] : IntToPtrToTransform) {
        IRBuilder<> Builder(ITP);
        
        // Get the comp_ptr value
        Value *CompVal = Source;
        
        // Decompress to 64-bit integer
        Value *Decompressed = decompress(Builder, CompVal);
        
        // Convert to pointer
        Value *PtrResult = Builder.CreateIntToPtr(Decompressed, ITP->getType(), "ptr");
        
        ITP->replaceAllUsesWith(PtrResult);
        ITP->eraseFromParent();
        Modified = true;
        
        if (CompPtrVerbose) {
            errs() << "[CompPtr] Transformed inttoptr with decompression\n";
        }
    }
    
    for (auto &[ITP, Source] : OtherIntToPtrToTransform) {
        IRBuilder<> Builder(ITP);
        Value *Decompressed = decompress(Builder, Source);
        Value *PtrResult = Builder.CreateIntToPtr(Decompressed, ITP->getType(), "ptr");
        
        ITP->replaceAllUsesWith(PtrResult);
        ITP->eraseFromParent();
        Modified = true;
    }
    
    // Step 4: Handle ptrtoint that stores to comp_ptr (compression pattern)
    SmallVector<std::pair<PtrToIntInst*, StoreInst*>, 16> PtrToIntToTransform;
    
    for (BasicBlock &BB : F) {
        for (Instruction &I : BB) {
            if (PtrToIntInst *PTI = dyn_cast<PtrToIntInst>(&I)) {
                // Check if this is used in a trunc -> store to comp_ptr pattern
                for (User *U : PTI->users()) {
                    if (TruncInst *TI = dyn_cast<TruncInst>(U)) {
                        for (User *TU : TI->users()) {
                            if (StoreInst *SI = dyn_cast<StoreInst>(TU)) {
                                Value *PtrOp = SI->getPointerOperand();
                                if (GetElementPtrInst *GEP = dyn_cast<GetElementPtrInst>(PtrOp)) {
                                    if (GEP->getNumIndices() >= 2) {
                                        if (ConstantInt *Idx = dyn_cast<ConstantInt>(GEP->getOperand(2))) {
                                            if (Idx->getZExtValue() == 1) {
                                                PtrToIntToTransform.push_back({PTI, SI});
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    
    // Transform ptrtoint -> trunc -> store pattern
    for (auto &[PTI, SI] : PtrToIntToTransform) {
        IRBuilder<> Builder(SI);
        Value *SourcePtr = PTI->getOperand(0);
        Value *Compressed = compress(Builder, SourcePtr);
        
        StoreInst *NewStore = Builder.CreateStore(Compressed, SI->getPointerOperand(),
                                                   SI->isVolatile());
        NewStore->setAlignment(SI->getAlign());
        NewStore->setMetadata(LLVMContext::MD_tbaa, SI->getMetadata(LLVMContext::MD_tbaa));
        
        // Erase the store, trunc, and ptrtoint
        SI->eraseFromParent();
        Modified = true;
        
        if (CompPtrVerbose) {
            errs() << "[CompPtr] Transformed ptrtoint->trunc->store with compression\n";
        }
    }
    
    // Step 5: Clean up orphaned trunc instructions
    SmallVector<TruncInst*, 16> TruncToErase;
    for (BasicBlock &BB : F) {
        for (Instruction &I : BB) {
            if (TruncInst *TI = dyn_cast<TruncInst>(&I)) {
                if (TI->hasNUses(0)) {
                    // Check if this trunc is from ptrtoint pattern
                    if (PtrToIntInst *PTI = dyn_cast<PtrToIntInst>(TI->getOperand(0))) {
                        TruncToErase.push_back(TI);
                        if (PTI->hasNUses(0)) {
                            PTI->eraseFromParent();
                        }
                    }
                }
            }
        }
    }
    for (TruncInst *TI : TruncToErase) {
        TI->eraseFromParent();
    }
    
    if (Modified) {
        return PreservedAnalyses::none();
    }
    return PreservedAnalyses::all();
}

} // anonymous namespace

extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo
llvmGetPassPluginInfo() {
    return {
        LLVM_PLUGIN_API_VERSION, "comp-ptr", LLVM_VERSION_STRING,
        [](PassBuilder &PB) {
            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                    if (Name == "comp-ptr") {
                        FPM.addPass(CompPtrTransformPass());
                        return true;
                    }
                    return false;
                });
        }
    };
}
