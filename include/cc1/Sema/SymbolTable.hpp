#pragma once
#include "cc1/Sema/Scope.hpp"
#include <vector>

class SymbolTable {
public:
  void clear() { scopes.clear(); }
  void push(Scope scope = {}) { scopes.push_back(std::move(scope)); }
  Scope pop() {
    Scope scope = std::move(scopes.back());
    scopes.pop_back();
    return scope;
  }
  Type *lookupTag(const std::string &name, bool currentOnly) const {
    for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
      auto found = it->tags.find(name);
      if (found != it->tags.end())
        return found->second;
      if (currentOnly)
        break;
    }
    return nullptr;
  }
  void bindTag(const std::string &name, Type *type) {
    scopes.back().tags.emplace(name, type);
  }
  Decl *lookup(const std::string &name) const {
    for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
      auto found = it->ordinary.find(name);
      if (found != it->ordinary.end())
        return found->second;
    }
    return nullptr;
  }
  Decl *lookupCurrent(const std::string &name) const {
    auto found = scopes.back().ordinary.find(name);
    return found == scopes.back().ordinary.end() ? nullptr : found->second;
  }
  void bind(Decl *decl) { scopes.back().ordinary[decl->name] = decl; }

private:
  std::vector<Scope> scopes;
};
