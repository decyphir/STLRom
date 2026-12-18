#ifndef SIGNAL_H
#define SIGNAL_H

#include <deque>
#include <iostream>
#include <fstream>
#include <limits>
#include <iomanip>
#include <cmath>
//#include <math.h>
#include <algorithm>
#include "interval.h"
// TODO maybe make TOP and BOTTOM static signal attribute ...
#define BOTTOM (-Signal::BigM) //-std::numeric_limits<double>::infinity()
#define TOP (Signal::BigM) //std::numeric_limits<double>::infinity()
// TODO be better that
#define ZERO_POS 1e-14
#define ZERO_NEG -1e-14

using namespace std;

namespace STLRom {

class Point {
public:
	double time;
	double value;

	Point(): time(0.), value(0.) { }
	Point(double t, double v) : time(t), value(v) { }
	void print_point(){cout << std::fixed << std::setprecision(5) <<"Time "<<time<<" Value "<<value<<endl;}
	
	inline
	bool operator==(const Point& that) const {
		return (time == that.time && value == that.value);
	}
	inline
	bool operator!=(const Point& that) const {
		return (time != that.time || value != that.value);
	}

	friend std::ostream & operator<<(std::ostream &, const Point &);
};

class Sample : public Point {
public:
	double derivative;

	Sample() {derivative =0;}
	Sample(double t, double v, double d) : Point(t,v), derivative(d) { }	

	double valueAt(const double &) const;
	double timeIntersect(const Sample &) const;

	void print_sample(){cout << std::fixed << std::setprecision(5) <<"Time "<<time<<" Value "<<value<< " Derivative "<< derivative << endl;}
	
	inline
	bool operator==(const Sample& that) const {
		return (time == that.time && value == that.value && derivative == that.derivative);
	}
	inline
	bool operator!=(const Sample& that) const {
		return (time != that.time || value != that.value || derivative != that.derivative);
	}

	friend std::ostream & operator<<(std::ostream &, const Sample &);
};

inline
double Sample::valueAt(const double & t) const {
	return value + derivative * (t - time);
}

inline
double Sample::timeIntersect(const Sample & point) const {
	return (value - point.value + (point.derivative * point.time) - (derivative * time)) / (point.derivative - derivative);
}

//piecewise-constant, right-continuous signals
class Sequence : public std::deque<Point> { 
public:
	Sequence() { }

	friend std::ostream & operator<<(std::ostream &, const Sequence &);
};

enum class Semantics {
		SPACE,
		LEFT_TIME,
		RIGHT_TIME,
		BOOLEAN
	};

//piecewise-linear, right-continuous signals
class Signal : public std::deque<Sample> {
public:

	static double BigM;
	static double Eps;

	// lower_signal and upper_signal are initialized with [-BigM, BigM] everywhere it is not specified
	std::deque<Sample> lower_signal;
	std::deque<Sample> upper_signal;
	
	// Guess that should be else where... 
	
	static Semantics semantics;

	// max time step inside nonlinear functions (mult), set by the monitor per request
	// +inf means data points only (old behavior)
	static double dt;

	inline static void set_semantics(const std::string& sem) {
		if (sem == "SPACE") {
			semantics = Semantics::SPACE;
		} else if (sem == "LEFT_TIME") {
			semantics = Semantics::LEFT_TIME;
		} else if (sem == "RIGHT_TIME") {
			semantics = Semantics::RIGHT_TIME;
		} else if (sem == "BOOLEAN") {
			semantics = Semantics::BOOLEAN;
		} else {
			throw std::invalid_argument("Invalid semantics string");
		}
	}

	inline static std::string get_semantics() {
		switch (semantics) {
			case Semantics::SPACE:
				return "SPACE";
			case Semantics::LEFT_TIME:
				return "LEFT_TIME";
			case Semantics::RIGHT_TIME:
				return "RIGHT_TIME";
			case Semantics::BOOLEAN:
				return "BOOLEAN";
			default:
				throw std::invalid_argument("Invalid semantics value");
		}
	}

	inline static void set_BigM(double val){
		BigM=val;
	}

	inline static int get_BigM(){
		return BigM;
	}

	inline static void set_Eps(double val){
		Eps=val;
	}

	inline static double get_Eps(){
		return Eps;
	}


	double beginTime;
	double endTime;
	Signal(): beginTime(0.), endTime(0.) { };
	Signal(double, double, int);
	Signal(double *, double *, int); //create continuous signal from array of sampling points (time, value) with linear interpolation
	Signal(double *, double *, double *, int); //create continuous signal from array of sampling points (time, value, derivative)
	// initialize signal with specified value(s) for lower_signal and upper_signal
	Signal(double, double, interval, int);
	Signal(double *, double *, interval *, int);
	// TODO also initialize derivative interval?
	// the crisp signal is initialized at the middle of the given interval(s)
	Signal(double, interval, int);
	//create signal from a deque of samples, the end time can be set (default to the last sample time)
	Signal(const std::deque<Sample>&, double end_time=-std::numeric_limits<double>::infinity());


	// Needed? Introduce bug with get_signal()
    // /** Copy constructor */
    // inline Signal(const Signal &other) : std::deque<Sample>(other) {
	// 	beginTime = other.beginTime;
	// 	endTime = other.endTime;
	// 	lower_signal = other.lower_signal;
	// 	upper_signal = other.upper_signal;
	// }

    // /** Copy assignment operator */
    // inline Signal &operator=(const Signal &other) {
	// 	std::deque<Sample>::operator=(other);
	// 	beginTime = other.beginTime;
	// 	endTime = other.endTime;
	// 	lower_signal = other.lower_signal;
	// 	upper_signal = other.upper_signal;
	// 	return *this;
	// }

    // /** Move constructor */
    // inline Signal(Signal &&other) noexcept {
	// 	beginTime = other.beginTime;
	// 	endTime = other.endTime;
	// 	lower_signal = std::move(other.lower_signal);
	// 	upper_signal = std::move(other.upper_signal);
	// }

    // /** Move assignment operator */
    // inline Signal &operator=(Signal &&other) noexcept {
	// 	std::deque<Sample>::operator=(std::move(other));
	// 	beginTime = other.beginTime;
	// 	endTime = other.endTime;
	// 	lower_signal = std::move(other.lower_signal);
	// 	upper_signal = std::move(other.upper_signal);
	// 	return *this;
	// }
    
	inline void clear_all() {
		clear();
		clear_bounds();
	}
	
	inline void clear_bounds() {
		lower_signal.clear();
		upper_signal.clear();
	}
	
	// itv = [v, v]
	void appendSample(double t, double v);
	void appendSample(double t, double v, double d);
    void appendSample(double t, double v, double d, bool interp);
	void appendConstantSample(double t, double v);
	void appendLinearSample(double t, double v);
	void appendLinearSample(double t, double v, double d);
	
	void appendSample(double t, double v, interval itv);
    void appendSample(double t, double v, double d, interval itv, interval d_itv, bool interp);

	// v = itv.mid()
	inline void appendSample(double t, interval itv) {
		appendSample(t, itv.mid(), itv);
	}

	// add samples to lower or upper signal
	void appendLowerSample(double t, double v);
	void appendLowerSample(double t, double v, double d);
    void appendLowerSample(double t, double v, double d, bool interp);
	void appendUpperSample(double t, double v);
	void appendUpperSample(double t, double v, double d);
    void appendUpperSample(double t, double v, double d, bool interp);

	// set lower and upper signal at a distance r from the crisp signal
    void inflate(double r);

	// Value at time t.
	// Outside the data it holds the end values, as resize does, and prints a warning.
	inline double valueAt(double t) const {
		if (empty()) {
			std::cout << "EMPTY Signal, returning 0." << std::endl;
			return 0.;
		}
		if (t < front().time - ZERO_POS) {
			std::cout << "Warning: value_at(" << t << ") is before the signal, returning the first value." << std::endl;
			return front().value;
		}
		if (t > endTime + ZERO_POS) {
			std::cout << "Warning: value_at(" << t << ") is after the signal, returning the last value." << std::endl;
			return back().valueAt(endTime);
		}
		auto it = std::upper_bound(begin(), end(), t,
			[](double val, const Sample& s) { return val < s.time; });
		if (it == begin())
			return front().value;
		return std::prev(it)->valueAt(t);
	}

	inline double derivativeAt(double t) const {
		if (!empty()) {
			auto it = std::lower_bound(
        		begin(), 
        		end(), 
        		t, 
        		[](const Sample& s, double val) { 
	    	        return s.time < val;     
				}
			);
			if (it != begin()) {
	        	auto last_valid = std::prev(it); 	    	
				return last_valid->derivative;  
			} else  {
				return it->derivative;
			}	               					    
		} else {
			std::cout << "EMPTY Signal, returning 0." << std::endl;
		 	return 0.;
		}
	}

	void simplify(); //remove sampling points where (y,dy) is continuous.
	void resize(double, double); //restricts/extends the signal to [s,t) with interpolation where not defined
	void resize(double, double, double); //restricts/extends the signal to [s,t) with default value v where not defined
	void shift(double); //shifts the signal of delta_t time units
	void reverse(); //reverses data points in a signal
    void addLastSample(); // add a sample at endTime. 
    void refine(double step); // add points at multiples of step inside a signal (does nothing when step=+inf)
    bool is_piecewise_constant() const; // true if every sample has zero derivative
	void to_sat();

	void read_from_file(const string& filename);
	void write_to_file(const string& filename) const;

	inline const std::deque<Sample>& getSamplesDeque() const {
    	return *this;
    }
	inline const std::deque<Sample>& getLowerDeque() const {
    	return this->lower_signal;
    }
	inline const std::deque<Sample>& getUpperDeque() const {
    	return this->upper_signal;
    }

	// write signal to file
	void dumpFile(const string filename) const {
		fstream ofs;
		ofs.open(filename.c_str(), std::ofstream::out);
		if (ofs.is_open()) {
			for (auto i = begin(); i != end(); i++) {
				ofs << *i << std::endl;
			}
			ofs.close();
		}
		else {
			cout << "Couldn't open file " << filename.c_str() << " for writing signal" << endl; // TODO implement exception
		}
	}

	/** Overloaded functions */
	bool operator==(const Signal& that) const;
	bool operator!=(const Signal& that) const;

	Signal operator+(const Signal& that) const;
	Signal operator-(const Signal& that) const;
	Signal operator*(double) const;
	Signal operator/(double) const;

    /** Robustness computation functions - all these methods first clear content */

    /// Signal becomes boolean version of signal argument (0 if <=0, 1 if > 0)
    void compute_boolean(const Signal&); 

	// Time robustness
    void compute_left_time_rob(const Signal&); 	
	void compute_right_time_rob(const Signal&); 
	

	/// Signal becomes neg of signal argument
    void compute_not(const Signal&); 

    /// Signal becomes conjunction (min) of the two arguments
    void compute_and(const Signal&, const Signal&);

    /// Signal becomes disjunction (max) of the two arguments
    void compute_or(const Signal&, const Signal&);

    /// Signal becomes implication (max of not x and y) of the two arguments
    void compute_implies(const Signal&, const Signal&);

    /// Signal becomes robust eventually of argument
    void compute_eventually(const Signal&); 

    /// ev_[0, a) 
    void compute_bounded_eventually(const Signal&, double);
    
    /// ev_[a,b]
    void compute_timed_eventually(const Signal&, double, double);

    /// Signal becomes robust globally of argument
    void compute_globally(const Signal&); 

    /// alw_[0, a) 
    void compute_bounded_globally(const Signal&, double);
    
    /// alw_[a,b]
    void compute_timed_globally(const Signal&, double, double);
    
    /// Signal becomes robust untimed until 
    void compute_until(const Signal &, const Signal &);
    
    /// until_[a,b]
    void compute_timed_until(const Signal&, const Signal&, double, double );

    /** TODO Auxiliary routines (should be privatized probably) */
    
    /// computes max lemire window of size a of argument signal 
    void compute_plateau_max(const Signal &, double);
    void compute_plateau_min(const Signal &, double);

	friend std::ostream & operator<<(std::ostream &, const Signal &);
};
}
#endif
