#include "cc1/AST/Type.hpp"
#include "cc1/AST/AST.hpp"
#include <cassert>

namespace {
std::string typeName(const Type *type) {
  if (!type)
    return "<null>";

  std::string name;
  static constexpr const char *builtins[] = {
      "void",
      "_Bool",
      "char",
      "signed char",
      "unsigned char",
      "short",
      "unsigned short",
      "int",
      "unsigned int",
      "long",
      "unsigned long",
      "long long",
      "unsigned long long",
      "float",
      "double",
      "long double",
  };
  static_assert(sizeof(builtins) / sizeof(builtins[0]) == Type::LONGDOUBLE + 1);
  if (type->kind <= Type::LONGDOUBLE) {
    name = builtins[type->kind];
  } else {
    switch (type->kind) {
    case Type::POINTER:
      name = typeName(type->pointee) + "*";
      if (type->quals.isConst)
        name += " const";
      if (type->quals.isVolatile)
        name += " volatile";
      return name;
    case Type::ARRAY:
      name = typeName(type->elemType) + "[";
      if (type->arraySize >= 0)
        name += std::to_string(type->arraySize);
      name += "]";
      break;
    case Type::FUNCTION:
      name = typeName(type->retType) + " (";
      for (size_t i = 0; i < type->params.size(); ++i) {
        if (i)
          name += ", ";
        name += typeName(type->params[i]);
      }
      if (type->variadic)
        name += type->params.empty() ? "..." : ", ...";
      name += ")";
      break;
    case Type::STRUCT:
    case Type::UNION:
      name = type->isStruct() ? "struct " : "union ";
      name += type->tagName().empty() ? "<anonymous>" : type->tagName();
      break;
    case Type::ENUM:
      name = "enum ";
      name += type->tagName().empty() ? "<anonymous>" : type->tagName();
      break;
    case Type::TYPEDEF:
      name = typeName(type->underlying);
      break;
    default:
      name = "?";
      break;
    }
  }
  if (type->quals.isVolatile)
    name = "volatile " + name;
  if (type->quals.isConst)
    name = "const " + name;
  return name;
}

} // namespace

std::string Type::str() const { return typeName(this); }

RecordDecl *Type::getRecordDecl() const {
  return (isStruct() || isUnion()) && recordDecl
             ? recordDecl->getCanonicalRecord()
             : nullptr;
}

EnumDecl *Type::getEnumDecl() const {
  return isEnum() && enumDecl
             ? static_cast<EnumDecl *>(enumDecl->canonicalDecl)
             : nullptr;
}

Type *Type::enumIntegerType() const {
  auto *decl = getEnumDecl();
  return decl ? decl->integerType : nullptr;
}

const std::string &Type::tagName() const {
  if (auto *record = getRecordDecl())
    return record->name;
  if (auto *decl = getEnumDecl())
    return decl->name;
  static const std::string empty;
  return empty;
}

bool Type::isComplete() const {
  if (kind == VOID || kind == FUNCTION)
    return false;
  if (kind == ARRAY)
    return arraySize > 0 && elemType && elemType->isComplete();
  if (kind == STRUCT || kind == UNION)
    return getRecordDecl() && getRecordDecl()->isComplete();
  if (kind == ENUM)
    return enumIntegerType() != nullptr;
  return true;
}

Type *TypePool::recordType(RecordDecl *declaration) {
  assert(declaration && "record type requires a declaration");
  if (declaration->type)
    return declaration->type;
  const bool structure = dynamic_cast<StructDecl *>(declaration) != nullptr;
  assert((structure || dynamic_cast<UnionDecl *>(declaration)) &&
         "expected a structure or union declaration");
  Type *type = make(structure ? Type::STRUCT : Type::UNION);
  type->recordDecl = declaration;
  declaration->type = type;
  return type;
}
