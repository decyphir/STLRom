/*
 * signal_expr.h
 *
 *  Created on: Apr 11, 2014
 *      Author: alex
 */

#ifndef SIGNAL_EXPR_H_
#define SIGNAL_EXPR_H_

#include "interval.h"
#include "signal.h"
#include "transducer.h"

namespace STLRom
{

    typedef vector<Signal>::const_iterator trace_data_iterator;

    /* signal_transducer: read data without transformation - has a variable name which must be
     * defined in the signal map   */
    class signal_transducer : public transducer
    {

    public:
        string variable;
        long int td_idx;

        signal_transducer() : variable("x"){};

        signal_transducer(string var)
        {
            variable = var;
        };

        void init_horizon(){};

        void init_valid_interval(){
            const Signal &data = trace_data_ptr->at(signal_map[variable]);
            if (data.empty()) {
                // no samples: backed at no time
                valid_start = std::numeric_limits<double>::infinity();
                valid_end = -std::numeric_limits<double>::infinity();
                return;
            }
            valid_start = data.beginTime;
            valid_end = data.endTime;
        };

        virtual signal_transducer *clone() const
        {

            signal_transducer *new_clone;
            new_clone = new signal_transducer(variable);
            new_clone->td_idx = td_idx;
            new_clone->trace_data_ptr = trace_data_ptr;
            new_clone->signal_map = signal_map;
            return new_clone;
        };

        virtual ~signal_transducer(){};

        virtual double compute_robustness();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);

        virtual void set_trace_data_ptr(const trace_data &trace)
        {
            trace_data_ptr = &trace;
            td_idx = 0;
        };
        virtual void set_param_map_ptr(const map<string, double> &map) {
            param_map_ptr= &map;            
        }
        virtual void set_interval_map_ptr(const map<string, interval> &map) {
            interval_map_ptr= &map;            
        }



        void print(ostream &os) const
        {
            os << variable << "["
               << "t"
               << "]";
        };

        void print() const
        {
            print(cout);
        };
    };

    
    class formula_signal_transducer : public unary_transducer
    {
        public:
            string formula;
            bool isFunction;

            explicit formula_signal_transducer(transducer *_child, string form, bool isFun) : transducer(), unary_transducer(_child), formula(form), isFunction(isFun)
            {
            }

            virtual formula_signal_transducer *clone() const
            {
                transducer *child_clone = child->clone();
                return new formula_signal_transducer(child_clone, formula, isFunction);
            }

            virtual ~formula_signal_transducer()
            {
            }

            double compute_robustness();

            void print() const
            {
                print(cout);
            };

            virtual void print(ostream &os) const
            {
                if (isFunction) {
                    child->print(os);
                } else {
                    os << formula;
                    os << "[t]";
                }
            };
    };

    class shifted_transducer: public timed_unary_transducer {

        public:
            string _name;
            string _shift; // as written: "c" or "-c", c a number or a parameter

            // I holds the shift like ev_[0,c] holds its bounds: a number, or a parameter name
            explicit shifted_transducer(transducer *_child, string name, string shift):
                transducer(), unary_transducer(_child), timed_unary_transducer(new interval(shift, shift), _child), _name(name), _shift(shift) {
            };

            virtual shifted_transducer* clone() const {
                transducer * child_clone= child->clone();
                return new shifted_transducer(child_clone, _name, _shift);
            }

            // the current shift: a parameter is read each time, so set_param works
            double shift() {
                if (I->begin_str.empty())
                    return I->begin;
                bool minus = (I->begin_str[0] == '-');
                double c;
                get_param(minus ? I->begin_str.substr(1) : I->begin_str, c);
                return minus ? -c : c;
            }

            // as in timed_unary_transducer, but with the sign of the shift
            void init_horizon() {
                child->set_horizon(start_time + shift(), end_time + shift());
            }

            void init_valid_interval() {
                child->init_valid_interval();
                valid_start = child->valid_start - shift();
                valid_end = child->valid_end - shift();
            }

            virtual ~shifted_transducer() {};

            double compute_robustness();

            void print() const{
                print(cout);
            };

            void print(ostream &os) const {
                os << _name;
                os << "[t";
                if (_shift[0] != '-') os << "+";
                os << _shift;
                os << "]";
            }
            ;

    };
    
    class constant_transducer : public transducer
    {
    public:
        string param;
        double value;
        interval itv;
        long int td_idx;
        bool rob_computed;

        constant_transducer()
        {
            value = 0.;
            itv = interval(0.);
            rob_computed = false;
        };
        constant_transducer(double val)
        {
            value = val;
            itv = interval(val);
            rob_computed = false;
        };
        constant_transducer(double low, double up)
        {
            itv = interval(low, up);
            value = itv.mid();
            rob_computed = false;
        };
        constant_transducer(const string &p);
        constant_transducer(const string &low, const string &up);
        constant_transducer(const interval &i);

        void init_horizon(){};

        virtual constant_transducer *clone() const
        {
            constant_transducer *T = new constant_transducer();
            T->td_idx = td_idx;
            T->trace_data_ptr = trace_data_ptr;
            T->param = param;
            T->value = value;
            T->itv = itv;
            T->rob_computed = rob_computed;
            return T;
        }

        virtual void set_trace_data_ptr(const trace_data &trace)
        {
            trace_data_ptr = &trace;
            td_idx = 0;
        };

        virtual void set_param_map_ptr(const map<string, double> &map) {
            param_map_ptr= &map;
            auto it = map.find(param);
            if (it != map.end())
            {
                value = (*it).second;
                itv = interval(value);
            }            
        }
        virtual void set_interval_map_ptr(const map<string, interval> &map) {
            interval_map_ptr= &map;
            auto it = map.find(param);
            if (it != map.end())
            {
                itv = (*it).second;
                value = itv.mid();
            }            
        }


        virtual ~constant_transducer(){};

        virtual double compute_robustness();
        virtual double compute_lower_rob() {
            if (!rob_computed)
                compute_robustness();
            return itv.begin;
        }
        virtual double compute_upper_rob() {
            if (!rob_computed)
                compute_robustness();
            return itv.end;
        }

        void print(ostream &os) const
        {
            if (param.empty()) {
                itv.is_degenerated() ? os << value : os << itv;
            } else {
                os << param;
            }
        };

        void print() const
        {
            print(cout);
        };
    };

    /* time transducer t */
    class time_transducer : public transducer
    {
    public:
        time_transducer(){};

        void init_horizon(){};

        virtual time_transducer *clone() const
        {
            time_transducer *T = new time_transducer();
            T->trace_data_ptr = trace_data_ptr;
            return T;
        }

        virtual ~time_transducer(){};

        virtual double compute_robustness();

        void print(ostream &os) const
        {
            os << "t";
        };

        void print() const
        {
            print(cout);
        };
    };

    /* Unary operators on signals */

    class abs_transducer : public unary_transducer
    {
    public:
        explicit abs_transducer(transducer *_child) : transducer(), unary_transducer(_child)
        {
        }

        virtual abs_transducer *clone() const
        {
            transducer *child_clone = child->clone();
            return new abs_transducer(child_clone);
        }

        virtual ~abs_transducer()
        {
        }

        double compute_robustness();

        void print() const
        {
            print(cout);
        };

        virtual void print(ostream &os) const
        {
            os << "abs(";
            child->print(os);
            os << ")";
        };
    };

    class unary_minus_transducer : public unary_transducer
    {
    public:
        explicit unary_minus_transducer(transducer *_child) : transducer(), unary_transducer(_child)
        {
        }

        virtual unary_minus_transducer *clone() const
        {
            transducer *child_clone = child->clone();
            return new unary_minus_transducer(child_clone);
        }

        virtual ~unary_minus_transducer()
        {
        }

        double compute_robustness();

        void print() const
        {
            print(cout);
        };

        virtual void print(ostream &os) const
        {
            if (dynamic_cast<binary_transducer *>(child) || dynamic_cast<unary_minus_transducer *>(child)) {
                os << "-(";
                child->print(os);
                os << ")";
            } else {
                os << "-";
                child->print(os);                
            }
        };
    };

    /* binary signal operators - all operators assume that left and right operand have the
     * same number of samples.
     */

    class plus_transducer : public binary_transducer
    {
    public:
        explicit plus_transducer(transducer *_childL, transducer *_childR) : transducer(), binary_transducer(_childL, _childR){};

        virtual plus_transducer *clone() const
        {
            transducer *childL_clone = childL->clone();
            transducer *childR_clone = childR->clone();
            return new plus_transducer(childL_clone, childR_clone);
        }

        virtual ~plus_transducer()
        {
        }

        double compute_robustness();
        void print() const
        {
            print(cout);
        };

        virtual void print(ostream &os) const
        {
            childL->print(os);
            os << " + ";
            if (dynamic_cast<unary_minus_transducer *>(childR)) {
                os << "(";
                childR->print(os);
                os << ")";
            } else {
                childR->print(os);
            }
        };
    };

    class minus_transducer : public binary_transducer
    {
    public:
        explicit minus_transducer(transducer *_childL, transducer *_childR) : transducer(), binary_transducer(_childL, _childR){};

        virtual minus_transducer *clone() const
        {
            transducer *childL_clone = childL->clone();
            transducer *childR_clone = childR->clone();
            return new minus_transducer(childL_clone, childR_clone);
        }

        virtual ~minus_transducer()
        {
        }

        double compute_robustness();
        void print() const
        {
            print(cout);
        };

        virtual void print(ostream &os) const
        {
            childL->print(os);
            os << " - ";
            if (dynamic_cast<binary_transducer *>(childR) || dynamic_cast<unary_minus_transducer *>(childR)) {
                os << "(";
                childR->print(os);
                os << ")";
            } else {
                childR->print(os);
            }
        };
    };

    class mult_transducer : public binary_transducer
    {
    public:
        explicit mult_transducer(transducer *_childL, transducer *_childR) : transducer(), binary_transducer(_childL, _childR){};

        virtual mult_transducer *clone() const
        {
            transducer *childL_clone = childL->clone();
            transducer *childR_clone = childR->clone();
            return new mult_transducer(childL_clone, childR_clone);
        }

        virtual ~mult_transducer()
        {
        }

        double compute_robustness();

        void print() const
        {
            print(cout);
        };

        virtual void print(ostream &os) const
        {
            if (dynamic_cast<binary_transducer *>(childL)) {
                os << "(";
                childL->print(os);
                os << ")";
            } else {
                childL->print(os);                
            }
            os << " * ";
            if (dynamic_cast<binary_transducer *>(childR) || dynamic_cast<unary_minus_transducer *>(childR)) {
                os << "(";
                childR->print(os);
                os << ")";
            } else {
                childR->print(os);                
            }
        };
    };

};
#endif /* SIGNAL_EXPR_H_ */
