#include "cc1/AST/AST.hpp"
#include <algorithm>
#include <unordered_set>
#include <utility>

RecordDecl *RecordDecl::getCanonicalRecord() const {
  auto *record = const_cast<RecordDecl *>(this);
  while (record->canonicalDecl != record)
    record = static_cast<RecordDecl *>(record->canonicalDecl);
  return record;
}

RecordDecl *RecordDecl::getDefinition() const {
  return getCanonicalRecord()->definition;
}

const std::vector<FieldDecl *> &RecordDecl::getFields() const {
  auto *body = getDefinition();
  static const std::vector<FieldDecl *> empty;
  return body ? body->fields : empty;
}

FieldDecl *RecordDecl::findField(const std::string &name) const {
  const auto &members = getFields();
  auto field =
      std::find_if(members.begin(), members.end(),
                   [&](const FieldDecl *field) { return field->name == name; });
  return field == members.end() ? nullptr : *field;
}

bool RecordDecl::redeclare(RecordDecl &previous) {
  auto *canonical = previous.getCanonicalRecord();
  if (getCanonicalRecord() == canonical)
    return true;
  if (getCanonicalRecord() != this || definition ||
      name.empty() || name != canonical->name ||
      bool(dynamic_cast<StructDecl *>(this)) !=
          bool(dynamic_cast<StructDecl *>(canonical)))
    return false;
  canonicalDecl = canonical;
  return true;
}

bool RecordDecl::setParsedFields(std::vector<FieldDecl *> members) {
  if (members.empty() || hasBody() || getDefinition())
    return false;
  // Ownership and indices must be assigned atomically, even for an invalid
  // list.
  std::unordered_set<FieldDecl *> seen;
  for (auto *field : members)
    if (!field || !field->type || field->parent || !seen.insert(field).second)
      return false;
  for (size_t i = 0; i < members.size(); ++i) {
    members[i]->parent = this;
    members[i]->index = i;
    members[i]->canonicalDecl = members[i];
  }
  fields = std::move(members);
  return true;
}

bool RecordDecl::completeDefinition() {
  if (!hasBody() || getDefinition())
    return false;
  getCanonicalRecord()->definition = this;
  return true;
}
