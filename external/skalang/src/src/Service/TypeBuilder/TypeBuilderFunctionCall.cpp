#include "Config/LoggerConfigLang.h"
#include "TypeBuilderFunctionCall.h"

#include "TypeBuilderCalculatorDispatcher.h"
#include "Service/SymbolTable.h"
#include "NodeValue/ScriptAST.h"
#include "NodeValue/AST.h"

SKA_LOGC_CONFIG(ska::LogLevel::Disabled, ska::TypeBuilderOperator<ska::Operator::FUNCTION_CALL>);

template <class OperateOn>
ska::TypeHierarchy CommonBuild(const ska::ScriptAST& script, OperateOn& node) {
	auto type = node.GetFunctionType();
	auto* functionNameNode = &node.GetFunctionNameNode();

	if (type.size() == 0) {
        throw std::runtime_error("Unable to get function return type");
    }

	// A declared object type stays the one of its factory, whatever the function that gives it
	const auto& returned = type.back();
	if (returned == ska::ExpressionType::OBJECT && returned.symbolTable() != nullptr) {
		return { returned, *returned.symbolTable() };
	}
	// (A function received as a parameter : what the function it is typed as returns)
	if (returned == ska::ExpressionType::OBJECT && functionNameNode->symbol() != nullptr && type.symbolTable() != nullptr &&
		functionNameNode->symbolTable() != type.symbolTable()) {
		return { returned, *type.symbolTable() };
	}
	return { returned, functionNameNode };
}

ska::TypeHierarchy ska::TypeBuilderOperator<ska::Operator::FUNCTION_CALL>::build(const ScriptAST& script, OperateOn node) {
	return CommonBuild(script, node);
}
