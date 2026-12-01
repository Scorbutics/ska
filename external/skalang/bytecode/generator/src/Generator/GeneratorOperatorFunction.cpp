#include "Config/LoggerConfigLang.h"
#include <string>
#include "GeneratorOperatorFunction.h"
#include "BytecodeCommand.h"
#include "Operation/OperationTypeFieldAccess.h"
#include "Generator/Value/BytecodeScriptGenerationHelper.h"
#include "Generator/ComputingOperations/BytecodeNLengthOperations.h"

SKA_LOGC_CONFIG(ska::LogLevel::Disabled, ska::bytecode::GeneratorOperator<ska::Operator::FUNCTION_DECLARATION>);

#define LOG_DEBUG SLOG_STATIC(ska::LogLevel::Debug, ska::bytecode::GeneratorOperator<ska::Operator::FUNCTION_DECLARATION>) << "%01c"

namespace ska {
	namespace bytecode {
		static InstructionOutput AddRelativeJumpInstruction(GenerationContext& context, InstructionOutput output) {
			auto jumpInstruction = Instruction { Command::JUMP_REL, Operand { static_cast<ska::Integer>(output.size()), OperandType::PURE }};
			auto result = InstructionOutput{ std::move(jumpInstruction) };
			result.push(std::move(output));
			const auto retOperand = result.operand();
			result.push(retOperand);
			return result;
		}
	}
}

ska::bytecode::InstructionOutput ska::bytecode::GeneratorOperator<ska::Operator::FUNCTION_DECLARATION>::generate(OperateOn node, GenerationContext& context) {
	LOG_DEBUG << "Generating prototype of \"" << node.GetFunctionName() << "\"...";
	auto valueGroup = generateNext(context.next(node.GetFunctionPrototype()));

	LOG_DEBUG << "Generating body...";
	const auto* functionSymbolInfo = context.getSymbolInfo(node.GetFunction());
	LOG_DEBUG << "Function Call symbol info : " << (functionSymbolInfo == nullptr || functionSymbolInfo->binding == std::numeric_limits<std::size_t>::max() ? "none" : "with binding");
	if (functionSymbolInfo == nullptr || functionSymbolInfo->binding == std::numeric_limits<std::size_t>::max() || functionSymbolInfo->bindingPassThrough) {
		valueGroup.push(generateNext(context.next(node.GetFunctionBody(), 1)));
	}

	LOG_DEBUG << "\nGenerated " << valueGroup << " with value " << valueGroup.operand();

	const auto returningFunctionType = node.GetFunctionPrototype().type().value().back();
	const auto isVoidReturningFunction = returningFunctionType == ExpressionType::VOID;
	const auto returnValueOperand = valueGroup.operand();
	// A body ending with a "return" statement already returned (its RET is the last instruction executed)
	const auto& functionBody = node.GetFunctionBody();
	const auto bodyEndsWithReturn = functionBody.size() > 0 && functionBody[functionBody.size() - 1].op() == Operator::RETURN;
	if (!bodyEndsWithReturn) {
		valueGroup.push(Instruction{ Command::RET, isVoidReturningFunction ? Operand{} : returnValueOperand });
	}

	// Locals and registers live in the call frame of each call : no clean-up required.
	// The prologue makes a cell of each local variable captured by a nested function (known once the body is generated).
	auto* scope = context.functionScope();
	assert(scope != nullptr);
	auto body = scope->prologue();
	body.push(std::move(valueGroup));
	auto fullFunction = AddRelativeJumpInstruction(context, std::move(body));

	// Closure creation, executed in the enclosing function frame when the declaration is reached :
	// the cells captured by the function are pushed, then END builds the function value with them.
	const auto& upvalueSources = scope->upvalueSources();
	for (const auto& source : upvalueSources) {
		fullFunction.push(Instruction{ Command::PUSH_CELL, source });
	}

	auto symbolFunction = context.querySymbolOrOperandFromEnclosingFunction(node.GetFunction());
	auto functionOperand = symbolFunction.operand();
	fullFunction.push(std::move(symbolFunction));
	fullFunction.push(Instruction{
		Command::END,
		functionOperand,
		Operand { -static_cast<ska::Integer>(fullFunction.size()), OperandType::PURE },
		upvalueSources.empty() ? Operand{} : Operand { static_cast<ska::Integer>(upvalueSources.size()), OperandType::PURE } });

	return fullFunction;
}

ska::bytecode::InstructionOutput ska::bytecode::GeneratorOperator<ska::Operator::FUNCTION_PROTOTYPE_DECLARATION>::generate(OperateOn node, GenerationContext& context) {
	auto result = InstructionOutput{ };
	// Obvisouly we pop in reverse order, because that's how a stack works (we previously pushed parameters in order in generation of Operator::FUNCTION_CALL)
	// Also, we avoid index 0, which is return type in reverse order
	applyGenerator(ApplyNOperations<Command::POP, decltype(node.begin())>, result, context, node.begin(), node.end() - 1);
	LOG_DEBUG << "\tParameters : " << result;
	return result;
}

static bool IsInstructionCommandClosed(const ska::bytecode::InstructionOutput& pack) {
	if (pack.back() == nullptr) {
		return false;
	}

	switch (pack.back()->command()) {
	case ska::bytecode::Command::ARR_LENGTH:
	case ska::bytecode::Command::STR_LENGTH:
		return true;
	default:
		return false;
	}
}

ska::bytecode::InstructionOutput ska::bytecode::GeneratorOperator<ska::Operator::FUNCTION_CALL>::generate(OperateOn node, GenerationContext& context) {
	// Built-in functions of maps : size(), has(key), keys(), get(key, default) ; of arrays : contains(value)
	if (node.GetFunctionNameNode().op() == Operator::FIELD_ACCESS) {
		auto fieldAccess = OperationType<Operator::FIELD_ACCESS>{ node.GetFunctionNameNode() };
		if (fieldAccess.GetObjectType() == ExpressionType::ARRAY && fieldAccess.GetFieldNameNode().name() == "contains") {
			auto result = generateNext(context.next(fieldAccess.GetObjectNameNode()));
			const auto array = result.operand();
			auto value = generateNext(context.next(node.GetFunctionParameterValue(0)));
			const auto valueOperand = value.operand();
			result.push(std::move(value));
			result.push(Instruction{ Command::ARR_HAS, context.queryNextRegister(), array, valueOperand });
			return result;
		}
		if (fieldAccess.GetObjectType() == ExpressionType::MAP) {
			const auto& fieldName = fieldAccess.GetFieldNameNode().name();
			auto result = generateNext(context.next(fieldAccess.GetObjectNameNode()));
			const auto map = result.operand();
			if (fieldName == "get") {
				// The default value, replaced by the value of the key when the map has it
				auto key = generateNext(context.next(node.GetFunctionParameterValue(0)));
				const auto keyOperand = key.operand();
				result.push(std::move(key));
				auto defaultValue = generateNext(context.next(node.GetFunctionParameterValue(1)));
				const auto defaultOperand = defaultValue.operand();
				result.push(std::move(defaultValue));
				const auto valueRegister = context.queryNextRegister();
				const auto hasRegister = context.queryNextRegister();
				result.push(Instruction{ Command::MOV, valueRegister, defaultOperand });
				result.push(Instruction{ Command::MAP_HAS, hasRegister, map, keyOperand });
				result.push(Instruction{ Command::JUMP_NIF, Operand { ska::Integer{ 1 }, OperandType::PURE }, hasRegister });
				result.push(Instruction{ Command::MAP_ACCESS, valueRegister, map, keyOperand });
				result.push(valueRegister);
			} else if (fieldName == "has") {
				auto key = generateNext(context.next(node.GetFunctionParameterValue(0)));
				const auto keyOperand = key.operand();
				result.push(std::move(key));
				result.push(Instruction{ Command::MAP_HAS, context.queryNextRegister(), map, keyOperand });
			} else {
				result.push(Instruction{ fieldName == "keys" ? Command::MAP_KEYS : Command::MAP_SIZE, context.queryNextRegister(), map });
			}
			return result;
		}
	}

	auto preCallValue = generateNext(context.next(node.GetFunctionNameNode()));
	LOG_DEBUG << "Function call : "<< node.GetFunctionNameNode().name() << " of type " << node.GetFunctionType();

	// Handle built-in type functions traduced directly to a bytecode instruction
	const auto* functionTypeSymbol = node.GetFunctionNameNode().symbol();
	if (IsInstructionCommandClosed(preCallValue)) {
		return preCallValue;
	}

	// Handle custom type functions
	const auto* functionSymbolInfo = functionTypeSymbol == nullptr ? nullptr : context.getSymbolInfo(*functionTypeSymbol);
	LOG_DEBUG << "Function Call symbol info : " << (functionSymbolInfo == nullptr || functionSymbolInfo->binding == std::numeric_limits<std::size_t>::max() ? "none" : "with binding");

	auto callInstruction = InstructionOutput {};
	if (functionSymbolInfo != nullptr && functionSymbolInfo->binding != std::numeric_limits<std::size_t>::max()) {
		callInstruction.push(Instruction{ Command::BIND, Operand { ScriptVariableRef{ functionSymbolInfo->binding, functionSymbolInfo->script}, OperandType::BIND_NATIVE}, Operand {static_cast<ska::Integer>(node.GetFunctionParameterSize()), OperandType::PURE} });
		if (functionSymbolInfo->bindingPassThrough) {
			callInstruction.push(Instruction{ Command::JUMP_ABS, std::move(preCallValue.operand()) });
		}
	} else {
		callInstruction.push(Instruction { Command::JUMP_ABS, std::move(preCallValue.operand()) });
	}
	auto result = std::move(preCallValue);

	applyGenerator(ApplyNOperations<Command::PUSH, decltype(node.rbegin())>, result, context, node.rbegin(), node.rend());
	LOG_DEBUG << " PUSH result : " << result;

	result.push(std::move(callInstruction));
	if (node.GetFunctionType().back() != ExpressionType::VOID) {
		result.push(Instruction{ Command::POP, context.queryNextRegister()});
	}

	LOG_DEBUG << "Output : " << result;
	return result;
}
