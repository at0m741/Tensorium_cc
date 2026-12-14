#include "cc1/AST/ASTContext.hpp"
#include "cc1/AST/ASTDump.hpp"
#include "cc1/AST/TypeLayout.hpp"
#include "cc1/Lex/Lexer.hpp"
#include "cc1/Parse/Parser.hpp"
#include "cc1/Sema/Sema.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace {
void expect(bool condition, const char *message) {
  if (!condition)
    throw std::runtime_error(message);
}

struct Fixture {
  std::string path;
  std::string source;
  std::ostringstream output;
  DiagnosticEngine diag;
  ASTContext ast;
  TargetInfo target = TargetInfo::x86_64();
  LangOptions options = LangOptions::forc99();
  Lexer lexer;
  Parser parser;
  TranslationUnit *unit;

  static std::string read(const std::string &path) {
    std::ifstream input(path);
    expect(static_cast<bool>(input), "cannot open record fixture");
    return {std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>()};
  }
  explicit Fixture(const char *name)
      : path(std::string(CC1_RECORD_SOURCE_DIR) + "/" + name + ".c"),
        source(read(path)), diag(path, source, output, DiagnosticColor::Never),
        lexer(source, path.c_str(), diag, options),
        parser(lexer, ast, diag, target, options), unit(parser.parse()) {}
};

FieldDecl *field(ASTContext &ast, const std::string &name, Type *type) {
  auto *result = ast.create<FieldDecl>();
  result->name = name;
  result->type = type;
  return result;
}

void sharesIdentityAcrossParsedReferencesAndQualification() {
  Fixture fixture("forward");
  expect(fixture.unit && !fixture.diag.hasErrors(),
         "forward fixture did not parse");
  auto &types = fixture.ast.getTypes();
  // Keep the original parser types alive across Sema's canonicalization.
  std::vector<Type *> snapshots;
  std::vector<Type *> structures;
  std::vector<Type *> unions;
  for (auto *decl : fixture.unit->decls) {
    Type *type = decl->type;
    if (type->isPointer())
      type = type->pointee;
    snapshots.push_back(type);
    (type->isStruct() ? structures : unions).push_back(type);
    expect(!type->isComplete(),
           "forward record was complete before definition");
  }
  {
    Sema sema(fixture.ast, fixture.diag, fixture.target);
    expect(sema.analyze(*fixture.unit), "record canonicalization failed");
  }
  auto *canonical = structures.front()->getRecordDecl();
  for (auto *type : structures)
    expect(type->getRecordDecl() == canonical,
           "parsed struct references did not share canonical identity");
  for (auto *type : unions)
    expect(type->getRecordDecl() == unions.front()->getRecordDecl(),
           "parsed union references did not share canonical identity");
  expect(structures[1]->quals.isConst && !structures[2]->quals.isConst,
         "canonicalization lost or leaked const qualification");

  auto *qualified = types.qualified(structures.front(), {true, true});
  auto *array = types.arrayOf(qualified, 2);
  expect(!getTypeLayout(*array, fixture.target) &&
             getTypeLayout(*types.ptrTo(qualified), fixture.target).has_value(),
         "only a pointer to an incomplete record should have a layout");
  expect(!array->isComplete(), "array of an incomplete record was complete");
  auto *definition = fixture.ast.create<StructDecl>();
  definition->name = "Node";
  auto *definitionType = types.recordType(definition);
  expect(definition->redeclare(*canonical),
         "could not link a definition declaration");
  auto *value = field(fixture.ast, "value", types.intTy());
  auto *next = field(fixture.ast, "next", types.ptrTo(definitionType));
  value->loc = {fixture.path.c_str(), 1, 1};
  expect(definition->completeDefinition({value, next}),
         "could not complete record");
  for (auto *type : structures)
    expect(type->isComplete() &&
               type->getRecordDecl()->getDefinition() == definition,
           "an existing type retained stale completeness");
  expect(qualified->isComplete() && array->isComplete(),
         "qualification or array type copied record completeness");
  auto layout = getTypeLayout(*array, fixture.target);
  expect(layout && layout->size == 32 && layout->alignment == 8,
         "layout did not follow a completed forward declaration");
  expect(&qualified->getRecordDecl()->getFields() == &definition->getFields(),
         "qualification copied record fields");
  expect(value->getParent() == definition && value->getIndex() == 0 &&
             next->getIndex() == 1 &&
             next->type->pointee->getRecordDecl() == canonical,
         "field ownership, indices or recursive pointer identity was lost");
  expect(value->loc.filename == fixture.path.c_str() && value->loc.line == 1,
         "field source location was lost");
  expect(qualified->str() == "const volatile struct Node",
         "qualified record type spelling changed");
  for (auto *type : unions)
    expect(!type->isComplete(),
           "completing a struct completed a different record");
  for (auto *decl : fixture.unit->decls)
    if (auto *record = dynamic_cast<RecordDecl *>(decl))
      expect(record->canonicalDecl == record->type->getRecordDecl(),
             "declaration and type canonical identities disagree");

  // Type/field pointers survive both AST growth and destruction of the
  // analyzer.
  for (unsigned i = 0; i < 2048; ++i)
    field(fixture.ast, "temporary", types.intTy());
  expect(canonical->findField("next") == next &&
             canonical->findField("value") == value,
         "AST growth invalidated field identity");
  std::ostringstream dump;
  dumpAST(definition, dump);
  expect(dump.str().find("FieldDecl value index=0") != std::string::npos &&
             dump.str().find("FieldDecl next index=1") != std::string::npos,
         "record AST dump did not traverse its definition fields");
}

void completesOnceAndPreservesOwnership() {
  ASTContext ast;
  auto &types = ast.getTypes();
  auto *record = ast.create<StructDecl>();
  record->name = "Record";
  auto *type = types.recordType(record);
  auto *item = field(ast, "item", types.intTy());
  expect(!record->completeDefinition({item, nullptr}) && !item->getParent() &&
             !type->isComplete(),
         "failed completion partially mutated the record");
  expect(!record->completeDefinition({item, item}) && !item->getParent(),
         "duplicate field identity was accepted");
  expect(record->completeDefinition({item}), "valid completion failed");
  auto *other = ast.create<StructDecl>();
  other->name = "Record";
  auto *otherType = types.recordType(other);
  expect(otherType->getRecordDecl() != type->getRecordDecl() &&
             !otherType->isComplete(),
         "equal tag spellings conflated distinct record identities");
  expect(!other->completeDefinition({item}) && item->getParent() == record,
         "a field was reassigned to another record");
  expect(!record->completeDefinition({}) && record->findField("item") == item,
         "record definition was replaced");
  expect(other->redeclare(*record) && otherType->isComplete(),
         "a later forward declaration lost the existing definition");
  auto *wrongKind = ast.create<UnionDecl>();
  wrongKind->name = "Record";
  types.recordType(wrongKind);
  expect(!wrongKind->redeclare(*record),
         "struct and union identities were merged");

  auto *anonymous = ast.create<StructDecl>();
  auto *secondAnonymous = ast.create<StructDecl>();
  auto *anonymousType = types.recordType(anonymous);
  auto *secondType = types.recordType(secondAnonymous);
  expect(anonymousType->getRecordDecl() != secondType->getRecordDecl() &&
             !secondAnonymous->redeclare(*anonymous),
         "anonymous record identities were merged");
}

void parsesAndChecksDefinitions() {
  Fixture definition("definition");
  expect(!definition.diag.hasErrors() && definition.unit->decls.size() == 1,
         "failed to parse recursive record");
  auto *node = dynamic_cast<StructDecl *>(definition.unit->decls.front());
  expect(node && node->hasBody() && !node->isComplete() &&
             node->declaredFields().size() == 2,
         "parser should retain the body until semantic completion");
  std::ostringstream dump;
  dumpAST(definition.unit, dump);
  expect(dump.str().find("FieldDecl next index=1") != std::string::npos,
         "untyped dump lost record members");
  Sema sema(definition.ast, definition.diag, definition.target);
  expect(sema.analyze(*definition.unit), "failed to complete recursive record");
  auto *next = node->findField("next");
  expect(next && next->type->isPointer() &&
             next->type->pointee->getRecordDecl() == node &&
             next->loc.line == 3 && next->loc.col == 18,
         "recursive field identity or identifier location was lost");
  for (auto *name : {"nested", "scopes", "name_buffer"}) {
    Fixture valid(name);
    Sema checker(valid.ast, valid.diag, valid.target);
    if (valid.diag.hasErrors() || !checker.analyze(*valid.unit))
      throw std::runtime_error(valid.output.str());
  }
}

void checksTargetLayouts() {
  Fixture fixture("layout");
  Sema sema(fixture.ast, fixture.diag, fixture.target);
  if (fixture.diag.hasErrors() || !sema.analyze(*fixture.unit))
    throw std::runtime_error(fixture.output.str());
  std::ostringstream dump;
  dumpAST(fixture.unit, dump, 0, true, &fixture.target);
  expect(dump.str().find("StructDecl Batch size=56 align=8") !=
                 std::string::npos &&
             dump.str().find("FieldDecl payload index=2 offset=40") !=
                 std::string::npos,
         "typed AST dump lost record or field layout");
  for (const auto &target :
       {TargetInfo::i386(), TargetInfo::x86_64(), TargetInfo::aarch64()}) {
    auto check = [&](const char *name, std::uint64_t size, unsigned alignment,
                     std::vector<std::uint64_t> offsets) {
      for (auto *decl : fixture.unit->decls) {
        if (decl->name != name)
          continue;
        auto layout = getTypeLayout(*decl->type, target);
        if (layout && layout->size == size && layout->alignment == alignment &&
            layout->fieldOffsets == offsets)
          return;
      }
      throw std::runtime_error("incorrect layout for " + std::string(name) +
                               " on " + target.triple);
    };
    check("Payload", 12, 4, {0, 0});
    if (target.arch == TargetInfo::I386) {
      check("Numeric", 36, 4, {0, 4, 12, 20, 32});
      check("Node", 12, 4, {0, 4, 8});
      check("Batch", 40, 4, {0, 4, 28});
    } else {
      if (target.arch == TargetInfo::X86_64)
        check("Numeric", 64, 16, {0, 8, 16, 32, 48});
      else
        check("Numeric", 40, 8, {0, 8, 16, 24, 32});
      check("Node", 16, 8, {0, 4, 8});
      check("Batch", 56, 8, {0, 8, 40});
    }
  }
  auto &types = fixture.ast.getTypes();
  auto *large = types.arrayOf(types.intTy(), 1073741824);
  auto wide = getTypeLayout(*large, TargetInfo::x86_64());
  expect(!getTypeLayout(*large, TargetInfo::i386()) && wide &&
             wide->size == 4294967296ULL,
         "array size must fit the target size_t");
  auto *padded = fixture.ast.create<StructDecl>();
  auto *type = types.recordType(padded);
  expect(
      padded->completeDefinition(
          {field(fixture.ast, "data", types.arrayOf(types.intTy(), 1073741823)),
           field(fixture.ast, "tail", types.charTy())}) &&
          !getTypeLayout(*type, TargetInfo::i386()),
      "trailing padding overflowed size_t");
}

void rejectsInvalidRecords() {
  struct Case {
    const char *name;
    const char *message;
    bool parseError = false;
  };
  const Case cases[] = {
      {"incomplete_member", "member access requires a complete"},
      {"sizeof_overflow", "object size exceeds the target size_t range"},
      {"before_definition", "member access requires a complete"},
      {"duplicate", "duplicate member 'x'"},
      {"redefinition", "redefinition of 'struct Data'"},
      {"recursive", "cannot contain itself by value"},
      {"inline_invalid", "cannot contain itself by value"},
      {"conflicting_tag", "conflicting tag kind"},
      {"invalid_arrow", "arrow member access requires a pointer"},
      {"invalid_dot", "requires '->' instead of '.'"},
      {"typedef_dot", "cannot access a member of typedef name 'lol'", true},
      {"typedef_arrow", "cannot access a member of typedef name 'lol'", true},
      {"typedef_value", "expected a value, found typedef name 'lol'"},
      {"array_assignment", "array 'char[100]' cannot be assigned as a whole"},
      {"recursive_array", "array element type must be a complete"},
      {"incomplete_field", "incomplete or invalid object type"},
      {"void_field", "incomplete or invalid object type"},
      {"function_field", "incomplete or invalid object type"},
      {"unknown_member", "no member named 'missing'"},
      {"const_array", "modifiable lvalue"},
      {"const_copy", "modifiable lvalue"},
      {"shadow", "incompatible assignment"},
      {"prototype", "conflicting declaration of 'visit'"},
      {"flexible", "flexible array members"},
      {"bit_field", "bit-fields", true},
      {"empty", "empty record", true},
      {"missing_name", "expected a field name", true},
      {"missing_brace", "expected '}'", true},
      {"missing_semicolon", "expected ';'", true},
  };
  for (const auto &test : cases) {
    Fixture fixture(test.name);
    if (fixture.diag.hasErrors() != test.parseError)
      throw std::runtime_error(fixture.path + ": wrong stage\n" +
                               fixture.output.str());
    if (!test.parseError) {
      Sema checker(fixture.ast, fixture.diag, fixture.target);
      if (checker.analyze(*fixture.unit))
        throw std::runtime_error("accepted invalid record in " + fixture.path);
    }
    if (fixture.output.str().find(test.message) == std::string::npos)
      throw std::runtime_error(fixture.path + ": " + fixture.output.str());
    if (std::string(test.name) == "duplicate") {
      const auto &records = fixture.diag.diagnostics();
      expect(records.size() == 2 && records[0].line == 3 &&
                 records[1].level == DiagnosticLevel::Note &&
                 records[1].line == 2 &&
                 !fixture.unit->decls.front()->type->isComplete(),
             "duplicate must identify both fields and leave the record "
             "incomplete");
    }
  }
}

void resolvesMembersThroughTheSharedDefinition() {
  for (const char *name : {"members", "const_member"}) {
    Fixture fixture(name);
    expect(!fixture.diag.hasErrors(), "member fixture did not parse");
    auto *record = dynamic_cast<RecordDecl *>(fixture.unit->decls.front());
    expect(record, "member fixture lost its forward declaration");
    Sema sema(fixture.ast, fixture.diag, fixture.target);
    if (std::string(name) == "const_member") {
      expect(!sema.analyze(*fixture.unit) &&
                 fixture.output.str().find("modifiable lvalue") !=
                     std::string::npos,
             "shared record definition lost const member protection");
      continue;
    }
    expect(sema.analyze(*fixture.unit), "member resolution failed");
    auto *value = record->findField("value");
    expect(value && record->getDefinition() == fixture.unit->decls[1],
           "forward declaration did not reach the parsed definition");
    unsigned reads = 0;
    for (auto *decl : fixture.unit->decls) {
      auto *fn = dynamic_cast<FuncDecl *>(decl);
      if (!fn || !fn->body)
        continue;
      auto *ret = dynamic_cast<ReturnStmt *>(fn->body->items.back());
      expect(ret && ret->value, "member fixture lost a return");
      Expr *expression = ret->value;
      while (auto *cast = dynamic_cast<ImplicitCastExpr *>(expression))
        expression = cast->operand;
      auto *member = dynamic_cast<MemberExpr *>(expression);
      expect(member && member->field == value &&
                 member->field->getIndex() == 0 &&
                 member->type->quals.isConst == (fn->name == "read_const"),
             "member did not retain field identity or const qualification");
      ++reads;
    }
    expect(reads == 3 && !value->type->quals.isConst,
           "member access mutated the canonical field type");
  }
}
} // namespace

int main() {
  try {
    sharesIdentityAcrossParsedReferencesAndQualification();
    completesOnceAndPreservesOwnership();
    parsesAndChecksDefinitions();
    checksTargetLayouts();
    rejectsInvalidRecords();
    resolvesMembersThroughTheSharedDefinition();
    std::cout << "[PASSED] record identity, qualification, completion and "
                 "field ownership\n";
  } catch (const std::exception &error) {
    std::cerr << "[FAILED] " << error.what() << '\n';
    return 1;
  }
  return 0;
}
