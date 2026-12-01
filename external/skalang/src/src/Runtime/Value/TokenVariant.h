#pragma once
#include <variant>
#include <memory>

#include "Integer.h"
#include "NativeFunction.h"
#include "ObjectMemory.h"
#include "StringShared.h"
#include "ScriptVariableRef.h"

namespace ska {
	using TokenVariant = std::variant<ScriptVariableRef, bool, ska::Integer, double, StringShared, ObjectMemory, NativeFunctionPtr>;
}
