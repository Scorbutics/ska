#include "Config/LoggerConfigLang.h"
#include "InterpreterCommandArrAccess.h"

SKA_LOGC_CONFIG(ska::LogLevel::Disabled, ska::bytecode::InterpreterCommand<ska::bytecode::Command::ARR_ACCESS>);
#define LOG_DEBUG SLOG_STATIC(ska::LogLevel::Debug, ska::bytecode::InterpreterCommand<ska::bytecode::Command::ARR_ACCESS>)
#define LOG_INFO SLOG_STATIC(ska::LogLevel::Info, ska::bytecode::InterpreterCommand<ska::bytecode::Command::ARR_ACCESS>)

SKALANG_BYTECODE_INTERPRETER_COMMAND_DECLARE(ARR_ACCESS)(ExecutionContext& context, const Operand& left, const Operand& right) {
  assert(IsMemoryOperand(left.type()));
  assert(right.type() != OperandType::EMPTY && right.type() != OperandType::BIND_NATIVE && right.type() != OperandType::BIND_SCRIPT);

  LOG_DEBUG << "Index cell node " << right << " of type " << right.type() << " of object \"" << context.getCell(left).convertString() << "\" of type " << left.type();

  const auto index = context.get<ska::Integer>(right);
  auto array = context.get<NodeValueArray>(left);
  LOG_INFO << "[Accessing cell at index " << index << "/" << array->size() << " of object " << left << "]";

  if(index >= array->size()) {
		throw std::runtime_error("invalid array access at index " + std::to_string(index) + " on array size " + std::to_string(array->size()));
  }
  const auto& result = (*array)[index];
  LOG_INFO << "[Cell content : " << result.convertString() << "]";
  // A value, never a reference : writing a field is done with ARR_SET.
  // (an object field aliasing a captured variable cell is resolved to the value of the cell)
  return result.resolved();
}
