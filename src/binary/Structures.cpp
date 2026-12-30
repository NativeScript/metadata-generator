#include "metagen/binary/Structures.h"

#include "metagen/binary/BinaryWriter.h"

namespace metagen::binary {

MetaFileOffset Meta::saveHeader(BinaryWriter& writer) {
  MetaFileOffset offset = writer.push_short(_flags);
  writer.push_byte(_introduced);
  writer.push_pointer(_names);
  return offset;
}

MetaFileOffset Meta::save(BinaryWriter& writer) {
  MetaFileOffset offset = saveHeader(writer);
  writer.push_short(_topLevelModule);
  return offset;
}

MetaFileOffset MemberMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = saveHeader(writer);
  if (_flags & BinaryFlags::MemberHasModule) {
    writer.push_short(_topLevelModule);
  }
  return offset;
}

MetaFileOffset JsCodeMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = Meta::save(writer);
  writer.push_pointer(_jsCode);
  return offset;
}

MetaFileOffset IntegerMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = Meta::save(writer);
  writer.push_signedVarint(_value);
  return offset;
}

// Runs of members, each led by its length and whether its members are
// constants, until an empty run.
MetaFileOffset EnumMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = Meta::save(writer);
  size_t next = 0;
  while (next < _members.size()) {
    bool isConstant = _members[next].isConstant;
    size_t end = next;
    while (end < _members.size() && _members[end].isConstant == isConstant) {
      end++;
    }
    writer.push_varint(static_cast<uint64_t>(end - next) << 1 |
                       (isConstant ? 1 : 0));
    for (; next < end; next++) {
      Member& member = _members[next];
      if (isConstant) {
        member.offset = member.constant.save(writer);
      } else {
        writer.push_pointer(member.name);
        writer.push_signedVarint(member.constant._value);
      }
    }
  }
  writer.push_varint(0);
  return offset;
}

MetaFileOffset RecordMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = Meta::save(writer);
  writer.push_pointer(_fieldNames);
  writer.push_pointer(_fieldsEncodings);
  return offset;
}

MetaFileOffset FunctionMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = Meta::save(writer);
  writer.push_pointer(_encoding);
  return offset;
}

MetaFileOffset VarMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = Meta::save(writer);
  writer.push_pointer(_encoding);
  return offset;
}

MetaFileOffset MethodMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = MemberMeta::save(writer);
  writer.push_pointer(_encoding);
  if (_flags & BinaryFlags::MethodHasConstructorTokens) {
    writer.push_pointer(_constructorTokens);
  }
  return offset;
}

MetaFileOffset PropertyMeta::save(BinaryWriter& writer) {
  if (_flags & BinaryFlags::PropertySetterIsImplied) {
    // Read as a method record that ends after the version, right in front of
    // the property.
    writer.push_short(static_cast<uint16_t>(
        BinaryFlags::MethodIsImpliedSetter |
        (_flags & (BinaryFlags::MemberIsOptional |
                   BinaryFlags::IsIosAppExtensionAvailable))));
    writer.push_byte(_introduced);
  }
  MetaFileOffset offset = MemberMeta::save(writer);
  if (_encoding) {
    writer.push_pointer(_encoding);
  }
  if (_getter) {
    writer.push_pointer(_getter);
  }
  if (_setter) {
    writer.push_pointer(_setter);
  }
  return offset;
}

MetaFileOffset BaseClassMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = Meta::save(writer);
  writer.push_pointer(_instanceMethods);
  writer.push_pointer(_staticMethods);
  writer.push_pointer(_instanceProperties);
  writer.push_pointer(_staticProperties);
  writer.push_pointer(_protocols);
  writer.push_short(static_cast<uint16_t>(_initializersStartIndex));
  return offset;
}

MetaFileOffset InterfaceMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = BaseClassMeta::save(writer);
  writer.push_pointer(_baseName);
  return offset;
}

MetaFileOffset ModuleMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = writer.push_byte(_flags);
  writer.push_pointer(_name);
  writer.push_pointer(_libraries);
  if (_flags & ModuleFlags::HasReexports) {
    writer.push_pointer(_reexports);
  }
  return offset;
}

MetaFileOffset LibraryMeta::save(BinaryWriter& writer) {
  MetaFileOffset offset = writer.push_byte(_flags);
  writer.push_pointer(_name);
  return offset;
}

MetaFileOffset TypeEncoding::save(BinaryWriter& writer) {
  return writer.push_byte(_type);
}

MetaFileOffset IdEncoding::save(BinaryWriter& writer) {
  MetaFileOffset offset = TypeEncoding::save(writer);
  writer.push_pointer(_protocols);
  return offset;
}

MetaFileOffset IncompleteArrayEncoding::save(BinaryWriter& writer) {
  MetaFileOffset offset = TypeEncoding::save(writer);
  _elementType->save(writer);
  return offset;
}

MetaFileOffset ConstantArrayEncoding::save(BinaryWriter& writer) {
  MetaFileOffset offset = TypeEncoding::save(writer);
  writer.push_int(_size);
  _elementType->save(writer);
  return offset;
}

MetaFileOffset ExtVectorEncoding::save(BinaryWriter& writer) {
  MetaFileOffset offset = TypeEncoding::save(writer);
  writer.push_int(_size);
  _elementType->save(writer);
  return offset;
}

MetaFileOffset DeclarationReferenceEncoding::save(BinaryWriter& writer) {
  MetaFileOffset offset = TypeEncoding::save(writer);
  writer.push_pointer(_name);
  return offset;
}

MetaFileOffset InterfaceIndexReferenceEncoding::save(BinaryWriter& writer) {
  MetaFileOffset offset = TypeEncoding::save(writer);
  writer.push_short(_index);
  return offset;
}

MetaFileOffset InterfaceDeclarationReferenceEncoding::save(
    BinaryWriter& writer) {
  MetaFileOffset offset = DeclarationReferenceEncoding::save(writer);
  writer.push_pointer(_protocols);
  return offset;
}

MetaFileOffset PointerEncoding::save(BinaryWriter& writer) {
  MetaFileOffset offset = TypeEncoding::save(writer);
  _target->save(writer);
  return offset;
}

MetaFileOffset SignatureEncoding::save(BinaryWriter& writer) {
  MetaFileOffset offset = TypeEncoding::save(writer);
  writer.push_byte(_encodingsCount);
  for (int i = 0; i < _encodingsCount; i++) {
    _encodings[i]->save(writer);
  }
  return offset;
}

MetaFileOffset AnonymousRecordEncoding::save(BinaryWriter& writer) {
  MetaFileOffset offset = TypeEncoding::save(writer);
  writer.push_byte(_fieldsCount);
  for (int i = 0; i < _fieldsCount; i++) {
    writer.push_pointer(_fieldNames[i]);
  }
  for (int i = 0; i < _fieldsCount; i++) {
    _fieldEncodings[i]->save(writer);
  }
  return offset;
}

}  // namespace metagen::binary
