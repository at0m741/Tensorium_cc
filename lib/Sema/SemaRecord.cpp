#include "cc1/Sema/Sema.hpp"

Type *Sema::resolveTag(Type *type, SourceLoc loc, bool standalone) {
  RecordDecl *record = type->recordDecl;
  auto *enumeration = type->enumDecl;
  Decl *tag = record ? static_cast<Decl *>(record) : enumeration;
  // A typedef can bring a previously bound tag into a scope that hides it.
  // Its identity is fixed at the typedef declaration.
  if (tag && !resolvedTags.insert(tag).second)
    return type;
  const auto &name = type->tagName();
  const bool definition = record ? record->hasBody()
                                 : enumeration && !enumeration->enumerators.empty();
  if (!name.empty()) {
    auto *previous = symbols.lookupTag(name, standalone || definition);
    if (!previous) {
      // Bind before checking fields so pointers can refer to this record.
      symbols.bindTag(name, type);
    } else {
      if (previous->kind != type->kind) {
        fail(tag ? tag->loc : loc,
             "conflicting tag kind for '" + name + "'");
        if (auto *prior = previous->getRecordDecl())
          diag.note(prior->loc, "previous tag declared here");
        else if (auto *prior = previous->getEnumDecl())
          diag.note(prior->loc, "previous tag declared here");
        return nullptr;
      }
      if (enumeration)
        enumeration->canonicalDecl = previous->getEnumDecl();
      if (record && !record->redeclare(*previous->getRecordDecl()))
        return fail(loc, "conflicting record identity for '" + name + "'");
    }
  }
  if (definition && enumeration && !checkEnumBody(*enumeration))
    return nullptr;
  if (definition && record && !checkRecordBody(*record))
    return nullptr;
  return type;
}

bool Sema::checkRecordBody(RecordDecl &record) {
  auto *canonical = record.getCanonicalRecord();
  if (canonical->isComplete() || !definingRecords.insert(canonical).second) {
    fail(record.loc, "redefinition of '" + record.type->str() + "'");
    auto *previous = canonical->getDefinition();
    diag.note(previous ? previous->loc : canonical->loc,
              "previous declaration is here");
    return false;
  }

  bool valid = true;
  std::unordered_map<std::string, FieldDecl *> names;
  for (auto *field : record.declaredFields()) {
    auto [first, inserted] = names.emplace(field->name, field);
    if (!inserted) {
      fail(field->loc, "duplicate member '" + field->name + "'");
      diag.note(first->second->loc, "previous member is here");
      valid = false;
    }
    auto *type = normalizeType(field->type, field->loc);
    if (!validateType(type, field->loc)) {
      valid = false;
      continue;
    }
    field->type = type;
    if (type->isArray() && type->arraySize < 0) {
      fail(field->loc, "flexible array members are not supported yet");
      valid = false;
    } else if (!type->isComplete()) {
      fail(field->loc, "field '" + field->name +
                           "' has incomplete or invalid object type '" +
                           type->str() + "'");
      if (type->getRecordDecl() == canonical)
        diag.note(record.loc, "a record can contain a pointer to itself, but "
                              "cannot contain itself by value");
      valid = false;
    }
  }
  definingRecords.erase(canonical);
  if (!valid)
    return false;
  if (!record.completeDefinition()) {
    fail(record.loc, "could not complete record definition");
    return false;
  }
  return true;
}
