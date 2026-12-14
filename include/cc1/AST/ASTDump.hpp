#pragma once
#include <iosfwd>
#include <ostream>

struct Node;
struct TargetInfo;

void dumpAST(const Node *node, std::ostream &out, unsigned depth = 0,
             bool typed = false, const TargetInfo *target = nullptr);
