#pragma once

#include "StringShared.h"
#include "NodeValue.h"

namespace ska {

	class BuiltinTypeMap {
	public:
		template <class ... Types>
		static const std::vector<std::string>& types() {
			static const auto ss = std::vector<std::string>{};
			int _[] = { 0, (buildType<Types>(ss), 0)... };
			(void)_;
			return ss;
		}

		template <class T, std::size_t Id>
		static T convertTypeFromScript(const std::vector<NodeValue>& vect) {
			assert(Id < vect.size());
			const auto& v = vect[Id];
			if constexpr (std::is_same<T, StringShared>()) {
				return std::make_shared<std::string>(v.convertString());
			} else if constexpr (std::is_same<T, int>()) {
				return static_cast<T>(v.convertNumeric());
			} else if constexpr (std::is_same<T, ska::Integer>()) {
				return static_cast<T>(v.convertNumeric());
			} else if constexpr (std::is_same<T, std::size_t>()) {
				return static_cast<T>(v.convertNumeric());
			} else if constexpr (std::is_same<T, float>()) {
				return static_cast<T>(v.convertNumeric());
			} else if constexpr (std::is_same<T, bool>()) {
				return static_cast<int>(v.convertNumeric()) != 0;
			} else if constexpr (std::is_same<T, double>()) {
				return static_cast<T>(v.convertNumeric());
			} else {
				throw std::runtime_error("Invalid type for bridge function");
			}
		}

	private:
		BuiltinTypeMap() = default;
		~BuiltinTypeMap() = default;

		template <class T>
		static void buildType(std::vector<std::string>& ss) {
			if constexpr (std::is_same<T, StringShared>()) {
				ss.push_back("string");
			} else if constexpr (std::is_same<T, int>()) {
				ss.push_back("int");
			} else if constexpr (std::is_same<T, ska::Integer>()) {
				ss.push_back("int");
			} else if constexpr (std::is_same<T, std::size_t>()) {
				ss.push_back("int");
			} else if constexpr (std::is_same<T, float>()) {
				ss.push_back("float");
			} else if constexpr (std::is_same<T, bool>()) {
				ss.push_back("bool");
			} else if constexpr (std::is_same<T, double>()) {
				ss.push_back("float");
			} else if constexpr (std::is_same<T, void>()) {
				ss.push_back("void");
			} else {
				throw std::runtime_error("Invalid type for bridge function");
			}
		}
	};
}
