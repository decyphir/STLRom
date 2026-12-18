/*
 * tools.h
 *
 *  Created on: Mar 31, 2014
 *      Author: alex
 */

#ifndef TOOLS_H_
#define TOOLS_H_
#include <stdlib.h>
#include <iostream>
#include <sstream>
#include <vector>
#include <map>
#include <algorithm>
#include "signal.h"



using namespace std;
using namespace STLRom;
typedef vector<Signal> trace_data; // small TODO: this is defined in transducer.h too, should not be probably

/**  string to double conversion */
inline bool s_to_d(std::string const& s,
                             double &x )
{
  std::istringstream i(s);
  x =0;
  char c;
  if (!(i >> x) || ( i.get(c)))
    return false;
  else
	return true;
}
string signal_map_to_string(map<string, int>); // TODO move in tools ?
	
/** double to string conversion */
inline string d_to_s(
	double const &x)
{
	std::ostringstream o;
	o << x;
	return o.str();
}

inline double bigM_clamping(double v) {
    return std::max(std::min(v, Signal::BigM), -Signal::BigM);
}

/** Returns a m x n random trace */ 
// TODO reimplement that 
// trace_data rand_trace_data( int m, int n);

const std::string current_date_time();

void print(const trace_data&); // TODO that too, maybe
bool read_trace(const string &trace_file_name, trace_data &data); // Yeah, we'll need a csv importer I guess
bool write_trace(const std::string& filename, const trace_data& signals);


template <typename BinaryOp, typename QuartOp>
void merge_signals_with_op(Signal &out, const Signal &zL, const Signal &zR, BinaryOp op_v, QuartOp op_d, bool detect_intersections)
{
    if (zL.empty() || zR.empty()) { out.clear_all(); return; } // an empty input (e.g. ltr/rtr with no sign change) gives empty
// #ifdef DEBUG__
//             printf(">>>Signal::merge:                            IN.\n");
//         cout << "IN zL:" << zL << endl;
//         cout << "IN zR:" << zR << endl;
// #endif
    auto itL = zL.begin();
    auto itR = zR.begin();

    auto last_itL = itL;
    auto last_itR = itR;
    
    double beginTime = std::max(zL.beginTime, zR.beginTime);
    double endTime   = std::min(zL.endTime,   zR.endTime);

    // Skip elements outside the overlap in the beginning
    while (itL != zL.end() && itL->time < beginTime) {
        last_itL = itL;
        ++itL;
    }
    
    while (itR != zR.end() && itR->time < beginTime) {
        last_itR = itR;
        ++itR;
    }


    double t_intersect = std::numeric_limits<double>::infinity();

    while (true) {

        double tL = (itL != zL.end()) ? itL->time : std::numeric_limits<double>::infinity();
        double tR = (itR != zR.end()) ? itR->time : std::numeric_limits<double>::infinity();

        double t = std::min(tL, tR);
        if (t > endTime) break;

        double vL, vR;
        double dL, dR;

        if (detect_intersections && t_intersect < t) {
            double v_intersect = last_itL->valueAt(t_intersect);
            out.appendSample(t_intersect, v_intersect, op_v(last_itL->derivative, last_itR->derivative));
        }

        if (tL < tR) {
            vL = itL->value;
            vR = last_itR->valueAt(t);

            dL = itL->derivative;
            dR = last_itR->derivative;

            last_itL = itL;
            ++itL;    

        } else if (tR < tL) {
            vL = last_itL->valueAt(t);
            vR = itR->value;

            dL = last_itL->derivative;
            dR = itR->derivative;

            last_itR = itR;
            ++itR;

        } else {
            vL = itL->value;
            vR = itR->value;

            dL = itL->derivative;
            dR = itR->derivative;

            last_itL = itL; last_itR = itR;
            ++itL; ++itR;
        }
        
        if (detect_intersections) {
            if (fabs(dR-dL) > ZERO_POS)
                t_intersect = (vL - vR) / (dR - dL) + t;
            else
                t_intersect = std::numeric_limits<double>::infinity();
        }
        
        out.appendSample(t, bigM_clamping(op_v(vL, vR)), op_d(vL, vR, dL, dR));
    }
    out.endTime = endTime;
// #ifdef DEBUG__
//         cout << "OUT: " << out << endl;
//         printf("<<<Signal::merge:                            OUT.\n");
// #endif
}

double crossing_event(double t, const Sample last_L, const Sample last_R);

void min_signal(Signal &out, const Signal& zL, const Signal& zR);
void max_signal(Signal &out, const Signal& zL, const Signal& zR);

#endif /* TOOLS_H_ */
