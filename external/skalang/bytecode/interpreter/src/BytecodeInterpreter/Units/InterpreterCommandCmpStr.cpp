#include "InterpreterCommandCmpStr.h"

SKALANG_BYTECODE_INTERPRETER_COMMAND_DECLARE(CMP_STR)(ExecutionContext& context, const Operand& left, const Operand& right) {
  return (*context.get<StringShared>(left) == *context.get<StringShared>(right)) ? ska::Integer{ 0 } : ska::Integer{ 1 };
}
