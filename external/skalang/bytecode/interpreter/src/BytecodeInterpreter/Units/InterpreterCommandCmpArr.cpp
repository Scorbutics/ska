#include "InterpreterCommandCmpArr.h"

SKALANG_BYTECODE_INTERPRETER_COMMAND_DECLARE(CMP_ARR)(ExecutionContext& context, const Operand& left, const Operand& right) {
  return (*context.get<NodeValueArray>(left) == *context.get<NodeValueArray>(right)) ? ska::Integer{ 0 } : ska::Integer{ 1 };
}
