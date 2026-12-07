#include <transducer.h>
#include <string>
#include <iostream>
#include <sstream>
#include <string>
#include <map>
#include "tools.h"
#include <exception>
#include <cmath>
#include "signal_expr.h"
#ifdef IS_PC
#include <minmax.h>
#endif
//#define DEBUG__

namespace STLRom {

    // struct used to track epsilon crossings
    struct Crossing {
        double t;
        bool isPlus; // true if crossing +epsilon, false if crossing -epsilon
        bool isAscending;
    };

    constant_transducer::constant_transducer(const string &p) {
        value = 0.;
        itv = interval();
        if (!s_to_d(p, value))  param = p; else  itv = interval(value);
        rob_computed = false;
    }

    // extend horizon to all valid data horizon when semantics is LTR or RTR
    void stl_atom::init_horizon() {
        double ext_start = start_time;
        double ext_end = end_time;
        Semantics sem = effective_semantics();
        if (sem == Semantics::LEFT_TIME || sem == Semantics::RIGHT_TIME) {
            if (std::isfinite(valid_start) && valid_start < start_time)
                ext_start = valid_start;
            if (std::isfinite(valid_end) && valid_end > end_time)
                ext_end = valid_end;
        }
        childL->set_horizon(ext_start, ext_end);
        childR->set_horizon(ext_start, ext_end);
    }

    constant_transducer::constant_transducer(const string &low, const string &up) {
        itv = interval();
        if (!s_to_d(low, itv.begin) || !s_to_d(up, itv.end))  param = low; // TODO what should we do?
        value = itv.mid();
        rob_computed = false;
    }

    constant_transducer::constant_transducer(const interval &i) {
        itv = i;
        value = itv.mid();
        rob_computed = false;
    }

    void stl_atom::compute_robustness(const Signal &left, const Signal &right, comparator comp, Signal* z) {

        double endTime = fmin(left.endTime, right.endTime);
        z->beginTime = fmax(left.beginTime, right.beginTime);

        auto itL = left.begin();
        auto itR = right.begin();

        // Skip elements outside the overlap in the beginning
        // Track the last skipped sample: it may be the only one covering the overlap
        auto last_itL = itL;
        auto last_itR = itR;
        while (itL != childL->z.end() && itL->time < z->beginTime) { last_itL = itL; ++itL; }
        while (itR != childR->z.end() && itR->time < z->beginTime) { last_itR = itR; ++itR; }

        // Iterate over both simultaneously
        bool first_pass = true;
        double t_prev, v_prev_neq, d_prev_neq;

        double tL = -std::numeric_limits<double>::infinity(), tR = -std::numeric_limits<double>::infinity();

        // Two crossing times can round to the same time (large times, steep
        // slopes): overwrite the last sample instead of losing the new one.
        auto add_point = [&](double t, double v, double d) {
            if (z->size() > 0 && t == z->endTime) { // point lies at the end of signal
                z->back().value = v;
                z->back().derivative = d;
            } else {
                z->appendSample(t, v, d);
            }
        };

        // epsilon crossings on the piece from the previous sample (t_prev) to time t
        auto check_crossings = [&](double t, double v_neq) {
            {

                // array to track +/- epsilon crossings
                Crossing events[2];
                int crossing_count = 0;
          
                // check for +epsilon crossing
                bool plus_descending_cross = v_prev_neq > Signal::Eps && d_prev_neq < 0 && v_neq < Signal::Eps;
                bool plus_ascending_cross = v_prev_neq < Signal::Eps && d_prev_neq > 0 && v_neq > Signal::Eps;
                bool plus_epsilon_cross = plus_ascending_cross || plus_descending_cross;
                double t_plus_epsilon_cross;
                if (plus_epsilon_cross) {
                    t_plus_epsilon_cross = t_prev + (Signal::Eps-v_prev_neq) / d_prev_neq; // t at which v is +eps
                    events[crossing_count++] = {t_plus_epsilon_cross, true, plus_ascending_cross};
                }

                // check for -epsilon crossing
                bool minus_descending_cross = v_prev_neq > -Signal::Eps && d_prev_neq < 0 && v_neq < -Signal::Eps;
                bool minus_ascending_cross = v_prev_neq < -Signal::Eps && d_prev_neq > 0 && v_neq > -Signal::Eps;
                bool minus_epsilon_cross = minus_ascending_cross || minus_descending_cross;
                double t_minus_epsilon_cross;
                if (minus_epsilon_cross) {
                    t_minus_epsilon_cross = t_prev + (-Signal::Eps-v_prev_neq) / d_prev_neq; // t at which v is -eps
                    events[crossing_count++] = {t_minus_epsilon_cross, false, minus_ascending_cross};
                }

                

                // sort events by time
                if (crossing_count == 2 && events[0].t > events[1].t) {
                    std::swap(events[0], events[1]);
                }

                for (int i = 0; i < crossing_count; i++) {
                    auto e = events[i];

                    // Rounded data or a jump can put the computed crossing at or
                    // after t; the sample at t already gives the correct state.
                    if (e.t >= t) continue;

                    if (e.isPlus) { // +epsilon crossing
                        if (comp == comparator::EQUAL) {
                            if (e.isAscending) { // leaving epsilon region
                                add_point(e.t, -Signal::Eps, -fabs(d_prev_neq));
                            } else { // entering epsilon region
                                add_point(e.t, Signal::Eps, 0.);
                            }
                        } else if (comp == comparator::GREATERTHAN) { 
                            if (e.isAscending) { // leaving epsilon region
                                add_point(e.t, Signal::Eps, d_prev_neq);
                            } else { // entering epsilon region
                                add_point(e.t, -Signal::Eps, 0.);
                            }
                        } else if (comp == comparator::LESSTHAN) { 
                            if (e.isAscending) { // leaving epsilon region
                                add_point(e.t, -Signal::Eps, -d_prev_neq);
                            } else { // entering epsilon region
                                add_point(e.t, -Signal::Eps, 0.);
                            }
                        }
                    } else { // -epsilon crossing
                        if (comp == comparator::EQUAL) { 
                            if (e.isAscending) { // entering epsilon region
                                add_point(e.t, Signal::Eps, 0.);
                            } else { // leaving epsilon region
                                add_point(e.t, -Signal::Eps, -fabs(d_prev_neq));
                            }
                        } else if (comp == comparator::GREATERTHAN) { 
                            if (e.isAscending) { // entering epsilon region
                                add_point(e.t, -Signal::Eps, 0.);
                            } else { // leaving epsilon region
                                add_point(e.t, -Signal::Eps, d_prev_neq);
                            }
                        } else if (comp == comparator::LESSTHAN) { 
                            if (e.isAscending) { // entering epsilon region
                                add_point(e.t, -Signal::Eps, 0.);
                            } else { // leaving epsilon region
                                add_point(e.t, Signal::Eps, -d_prev_neq);
                            }
                        }
                    } 
                }
            }

        };

        while(tL < endTime || tR < endTime) {
            tL = (itL != left.end()) ? itL->time : std::numeric_limits<double>::infinity();
            tR = (itR != right.end()) ? itR->time : std::numeric_limits<double>::infinity();

            
            double vR, vL;

            // Stop when we overtake the overlap
            if(fmin(tL, tR) > endTime) break;

            double t, vt, dt, d_neq, v_neq;

            bool advance_L = false;
            bool advance_R = false;

            auto& sL = (itL != childL->z.end()) ? *itL : *(last_itL);
            auto& sR = (itR != childR->z.end()) ? *itR : *(last_itR);

            double dL = (sL).derivative;
            double dR = (sR).derivative;

            if(tL < tR) {
                t = tL;
                advance_L = true;

                vL = (sL).value;
                vR = (*last_itR).valueAt(t);

                dR = last_itR->derivative;
            } else if (tL > tR) {
                t = tR;
                advance_R = true;

                vL = (*last_itL).valueAt(t);
                vR = (sR).value;

                dL = last_itL->derivative;
            } else { // equality (might cause issues)
                t = tL;
                advance_L = true;
                advance_R = true;

                vL = (sL).value;
                vR = (sR).value;
            }
            
            v_neq = vL - vR;
            d_neq = dL - dR;
            // fill z at time t
            switch (comp)
            {
            case comparator::LESSTHAN:
                vt = -v_neq;
                dt = -d_neq;

                if (fabs(vt) < Signal::Eps || (vt == Signal::Eps && dt < 0) || (vt == -Signal::Eps && dt > 0)) {
                    vt = -Signal::Eps;
                    dt = 0;
                }
                break;
            case comparator::GREATERTHAN:
                vt = v_neq;
                dt = d_neq;


                if (fabs(vt) < Signal::Eps || (vt == Signal::Eps && dt < 0) || (vt == -Signal::Eps && dt > 0)) {
                    vt = -Signal::Eps;
                    dt = 0;
                }

                break;
            case comparator::EQUAL:
                
                vt = -fabs(v_neq);

                if (vL > vR || (vL == vR && dL > dR)) {
                    dt = dR - dL;
                } else {
                    dt = dL - dR;
                }
                

                if ((v_neq < Signal::Eps && v_neq > -Signal::Eps) || (v_neq == Signal::Eps && d_neq < 0) || (v_neq == -Signal::Eps && d_neq > 0)) {
                    vt = Signal::Eps;
                    dt = 0;   
                }
                
                break;
            }

            if (!first_pass) check_crossings(t, v_neq);

            z->appendSample(t, vt, dt);

            t_prev = t;
 
            d_prev_neq = d_neq;
            v_prev_neq = v_neq;

            if (advance_L && itL != left.end()) {last_itL = itL; itL++;}
            if (advance_R && itR != right.end()) {last_itR = itR; itR++;}

            first_pass = false;
        }
      
        // the last piece, from the last sample to endTime, can also cross the epsilon band
        if (!first_pass && t_prev < endTime)
            check_crossings(endTime, v_prev_neq + d_prev_neq*(endTime - t_prev));

        //z.endTime = endTime;        
        z->endTime = childL->end_time; // end_time, unless LEFT_TIME or RIGHT_TIME extended it
    }
       
    double stl_atom::compute_robustness() {
#ifdef DEBUG__
        printf(">> stl_atom::compute_robustness:              IN.\n");
        cout<< "start_time:" << start_time << " end_time:" << end_time << endl;
#endif

        childL->compute_robustness();
        childR->compute_robustness();

        if (comp == comparator::IN) {
            // x IN [a,b] <=> not ( x < a OR x > b )
            childR->compute_lower_rob();
            childR->compute_upper_rob();
            Signal childR_low = Signal(childR->z.lower_signal); // a
            childR_low.endTime = childR->end_time;
            Signal childR_up = Signal(childR->z.upper_signal); // b
            childR_up.endTime = childR->end_time;

            Signal z_lt, z_gt, z_or;
            compute_robustness(childL->z, childR_low, comparator::LESSTHAN, &z_lt);
            compute_robustness(childL->z, childR_up, comparator::GREATERTHAN, &z_gt);
            z_or.compute_or(z_lt, z_gt);            
            z.compute_not(z_or);
        } else {
            compute_robustness(childL->z, childR->z, comp, &z);
        }

        Signal z_space;
        switch (effective_semantics()) {
			case Semantics::SPACE:
                z.simplify();
	        	return z.front().value;    
			case Semantics::LEFT_TIME:
                z_space = z;
                z.compute_left_time_rob(z_space);
                if (z.empty()) return std::numeric_limits<double>::quiet_NaN();
                if (childL->start_time < start_time || childL->end_time > end_time)
                    z.resize(start_time, end_time);
                return z.front().value;
            case Semantics::RIGHT_TIME:
                z_space = z;
                z.compute_right_time_rob(z_space);
                if (z.empty()) return std::numeric_limits<double>::quiet_NaN();
                if (childL->start_time < start_time || childL->end_time > end_time)
                    z.resize(start_time, end_time);
                return z.front().value;
            case Semantics::BOOLEAN:
                z_space = z;
                z.compute_boolean(z_space);
                return z.front().value;
			default:
				throw std::invalid_argument("Invalid semantics value");
		}    
        
#ifdef DEBUG__
        cout << "OUT z:" << z << endl;
        printf("<< stl_atom::compute_robustness:              OUT.\n");
#endif
    }
    
    double signal_transducer::compute_robustness() {
#ifdef DEBUG__
        printf(">> signal_transducer::compute_robustness:     IN.\n");
        cout<< "start_time:" << start_time << " end_time:" << end_time << endl;
#endif
        short i = signal_map[variable];
        z = trace_data_ptr->at(i); // that a deep copy right ?

        z.resize(start_time,end_time); // TODO we should note here what the data horizon available is 

        #ifdef DEBUG__
        cout << "OUT z:" << z << endl;
        printf("<< signal_transducer::compute_robustness      OUT.\n");
#endif
        return z.front().value;
    }

    double constant_transducer::compute_robustness() {

#ifdef DEBUG__
        printf(">> constant_transducer::compute_robustness:IN.\n");
        cout<< "start_time:" << start_time << " end_time:" << end_time << endl;
#endif
        
        // TODO exception if parameter not found for some reason ? For now, we get 0. as a default silent value.
        if (!param.empty())
        {
            if (!get_param(param,value)) {
                if (!get_interval(param,itv)) {
                    cout << "Parameter " << param << " not found (?)." << endl;
                } else {
                    value = itv.mid();
                }
            } else {
                itv = interval(value);
            }
        }

        z.clear_all();
        z.appendSample(start_time,value,itv);
        // z.appendSample(end_time,value,itv);
        z.endTime = end_time;
        rob_computed = true;
        
#ifdef DEBUG__
        cout << "OUT z:" << z << endl;
        printf("<< constant_transducer::compute_robustness OUT.\n");
#endif
        return value;
    }


    double time_transducer::compute_robustness() {
        z.clear();
        z.appendSample(start_time, start_time, 1.);
        z.endTime = end_time;
        return start_time;
    }

    void stl_atom::fill_robustness_map(robustness_map_t &rob_map, int depth) {
        childL->fill_robustness_map(rob_map, depth+1);
        childR->fill_robustness_map(rob_map, depth+1);
        
        rob_map[this->get_formula_string()] = robustness_info{depth, &z};
    }

    void stl_atom::fill_online_robustness_map(robustness_map_t &rob_map, int depth) {
        childL->fill_online_robustness_map(rob_map, depth+1);
        childR->fill_online_robustness_map(rob_map, depth+1);
        

        rob_map[this->get_formula_string()] = robustness_info{depth, &z};
    }

    void signal_transducer::fill_robustness_map(robustness_map_t &rob_map, int depth) {
        rob_map[this->variable] = robustness_info{depth, &z};
    }

    void signal_transducer::fill_online_robustness_map(robustness_map_t &rob_map, int depth) {
        rob_map[this->variable] = robustness_info{depth, &z};
    }

}

