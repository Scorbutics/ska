#pragma once
#include <functional>
#include <random>

namespace ska{
	class NumberUtils {

	private:
		NumberUtils();

	public:
		~NumberUtils();
		static double tangen(double x);

		static float random(float min, float max);
		static float fastInverseSquareroot(float number);
		static double random(double min, double max);

		template <class T>
		static void hashCombine(std::size_t& seed, const T& value) {
			seed ^= std::hash<T>()(value) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
		}

		static float exponential(float i);
		static int random(int min, int max);
		// The seed of the random draws : SKA_SEED (environment) when set, else one picked at the start. The same seed
		// gives the same draws (ska-run --seed). Other generators take theirs from "newSeed" to follow it.
		static unsigned int seed();
		static bool seedFromEnvironment();
		static unsigned int newSeed();
		// The draws from now on (a check in a game already running) : the same seed gives the same ones
		static void reseed(unsigned int seed);
		static double arctan(float x, float y);

		template <typename T>
		static T maximum(T a, T b) {
			return a > b ? a : b;
		}

		template <typename T>
		static T minimum(T a, T b) {
			return a < b ? a : b;
		}

		static double cosinus(double angle);
		static float fastSin(float x);
		static double sinus(double angle);

		static double absolute(double i);
		static unsigned int absolute(int i);
		static int round(float f);

		static double squareroot(const double i);
		static unsigned int getMax10Pow(const int num);

		static bool isLowValue(double v, double threshold);

		static int calculateSlopeSign(int dest, int src);
		static float fastAtan2(float y, float x);

	};
}

