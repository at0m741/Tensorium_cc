#include "cc1/AST/AST.hpp"
#include "cc1/AST/ConstantExpr.hpp"
#include "cc1/AST/Type.hpp"
#include "cc1/Basic/TargetInfo.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void expect(bool condition) {
  if (!condition)
    throw std::runtime_error("constant expression boundary check failed");
}
IntLitExpr literal(Type &type, long long value) {
  IntLitExpr expr;
  expr.type = &type;
  expr.val = value;
  return expr;
}
} // namespace

int main() {
  try {
    Type longType(Type::LONG), unsignedType(Type::UINT);
    auto max32 = literal(longType, 2147483647);
    auto one = literal(longType, 1);
    BinaryExpr sum;
    sum.type = &longType;
    sum.op = BinaryOp::ADD;
    sum.lhs = &max32;
    sum.rhs = &one;
    auto result32 = evaluateIntegerConstant(sum, TargetInfo::i386());
    auto result64 = evaluateIntegerConstant(sum, TargetInfo::x86_64());
    expect(!result32.value &&
           result32.error == ConstantEvalError::SignedOverflow);
    expect(result64.value && result64.value->bits == 2147483648ULL &&
           result64.value->bitWidth == 64);

    auto maximum = literal(longType, std::numeric_limits<long long>::max());
    sum.lhs = &maximum;
    auto overflow64 = evaluateIntegerConstant(sum, TargetInfo::x86_64());
    expect(!overflow64.value &&
           overflow64.error == ConstantEvalError::SignedOverflow);

    auto minimum = literal(longType, std::numeric_limits<long long>::min());
    UnaryExpr negate;
    negate.type = &longType;
    negate.op = UnaryOp::NEG;
    negate.operand = &minimum;
    auto negated = evaluateIntegerConstant(negate, TargetInfo::x86_64());
    expect(!negated.value &&
           negated.error == ConstantEvalError::SignedOverflow);

    auto unsignedMax = literal(unsignedType, 4294967295LL);
    auto unsignedOne = literal(unsignedType, 1);
    sum.type = &unsignedType;
    sum.lhs = &unsignedMax;
    sum.rhs = &unsignedOne;
    auto wrapped = evaluateIntegerConstant(sum, TargetInfo::x86_64());
    expect(wrapped.value && wrapped.value->bits == 0 &&
           wrapped.value->isUnsigned);

    Type shortType(Type::SHORT);
    auto negativeShort = literal(shortType, -7);
    ImplicitCastExpr extend;
    extend.type = &longType;
    extend.kind = ImplicitCastKind::Arithmetic;
    extend.operand = &negativeShort;
    auto extended = evaluateIntegerConstant(extend, TargetInfo::x86_64());
    expect(extended.value && extended.value->bits == ~std::uint64_t{6});

    auto zero = literal(longType, 0);
    auto minusOne = literal(longType, -1);
    BinaryExpr operation;
    operation.type = &longType;
    operation.lhs = &minimum;
    operation.rhs = &minusOne;
    for (auto op : {BinaryOp::DIV, BinaryOp::MOD}) {
      operation.op = op;
      auto overflow = evaluateIntegerConstant(operation, TargetInfo::x86_64());
      expect(!overflow.value &&
             overflow.error == ConstantEvalError::SignedOverflow);
      operation.rhs = &zero;
      auto division = evaluateIntegerConstant(operation, TargetInfo::x86_64());
      expect(!division.value &&
             division.error == ConstantEvalError::DivisionByZero);
      operation.rhs = &minusOne;
    }

    auto negative = literal(longType, -9);
    auto count = literal(longType, 2);
    operation.op = BinaryOp::RSHIFT;
    operation.lhs = &negative;
    operation.rhs = &count;
    auto shifted = evaluateIntegerConstant(operation, TargetInfo::x86_64());
    expect(shifted.value && shifted.value->bits == ~std::uint64_t{2});
    operation.lhs = &one;
    for (long long invalidCount : {-1LL, 64LL, 4294967296LL}) {
      count.val = invalidCount;
      auto invalid = evaluateIntegerConstant(operation, TargetInfo::x86_64());
      expect(!invalid.value &&
             invalid.error == ConstantEvalError::InvalidShift);
    }
    operation.op = BinaryOp::LSHIFT;
    count.val = 63;
    auto overflowShift =
        evaluateIntegerConstant(operation, TargetInfo::x86_64());
    expect(!overflowShift.value &&
           overflowShift.error == ConstantEvalError::SignedOverflow);
    Type unsignedLong(Type::ULONG);
    operation.type = &unsignedLong;
    auto unsignedWideOne = literal(unsignedLong, 1);
    operation.lhs = &unsignedWideOne;
    auto high = evaluateIntegerConstant(operation, TargetInfo::x86_64());
    expect(high.value && high.value->bits == (std::uint64_t{1} << 63));

    // Unevaluated arms must not trigger an arithmetic error.
    operation.type = &longType;
    operation.op = BinaryOp::DIV;
    operation.lhs = &one;
    operation.rhs = &zero;
    BinaryExpr lazy;
    lazy.type = &longType;
    lazy.lhs = &zero;
    lazy.rhs = &operation;
    lazy.op = BinaryOp::AND;
    auto skipped = evaluateIntegerConstant(lazy, TargetInfo::x86_64());
    expect(skipped.value && skipped.value->bits == 0);
    lazy.op = BinaryOp::OR;
    lazy.lhs = &one;
    skipped = evaluateIntegerConstant(lazy, TargetInfo::x86_64());
    expect(skipped.value && skipped.value->bits == 1);
    TernaryExpr conditional;
    conditional.type = &longType;
    conditional.cond = &one;
    conditional.then = &one;
    conditional.els = &operation;
    skipped = evaluateIntegerConstant(conditional, TargetInfo::x86_64());
    expect(skipped.value && skipped.value->bits == 1);
    conditional.cond = &zero;
    auto evaluated = evaluateIntegerConstant(conditional, TargetInfo::x86_64());
    expect(!evaluated.value &&
           evaluated.error == ConstantEvalError::DivisionByZero);

    Type intType(Type::INT);
    CharLitExpr character;
    character.type = &intType;
    character.val = 'A';
    auto code = evaluateIntegerConstant(character, TargetInfo::i386());
    expect(code.value && code.value->bitWidth == 32 && code.value->bits == 65);
    character.val = static_cast<char>(255);
    code = evaluateIntegerConstant(character, TargetInfo::x86_64());
    expect(code.value && code.value->bits == 4294967295ULL);

    IdentExpr object;
    object.type = &longType;
    expect(!evaluateIntegerConstant(object, TargetInfo::x86_64()).value);
    return 0;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
