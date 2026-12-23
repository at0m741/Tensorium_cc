#pragma once

#include <unordered_map>
#include <vector>

struct Decl;
struct Expr;
struct FuncDecl;
struct Node;

class LocalStorageAnalysis {
public:
  // Analyze a function after semantic analysis.
  void analyze(const FuncDecl &function);
  // SSA requires an initializer that dominates every use.
  bool needsStorage(const Decl *decl) const;
  // Counts syntactic writes after initialization, not dynamic executions.
  bool hasSingleUnaliasedWrite(const Decl *decl) const;

private:
  struct Usage {
    unsigned writes = 0;
    bool addressTaken = false;
    bool referencedInInitializer = false;
  };

  std::unordered_map<const Decl *, Usage> usage;
  std::vector<const Decl *> *switchLocals = nullptr;

  const Decl *initializingDecl = nullptr;
  bool conservative = false;

  const Usage *trackedScalar(const Decl *decl) const;
  void visitNode(const Node *node);
  void visitExpr(const Expr *expr);

  void markWritten(const Expr *expr);
  void markAddressTaken(const Expr *expr);
};
