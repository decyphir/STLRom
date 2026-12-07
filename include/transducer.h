#ifndef __TRANSDUCER_H
#define __TRANSDUCER_H
#include <map>
#include <limits>
#include <stdlib.h>
#include <vector>
#include <iterator>
#include <string>
#include <sstream>
#include "robustness.h"
#include "interval.h"
#include "signal.h"

using namespace std;

#pragma warning (disable : 4482)

namespace STLRom {

    typedef vector<Signal> trace_data;

    struct robustness_info
    {
        int depth;
        const Signal* z;
    };
    
    typedef map<string, robustness_info> robustness_map_t;

    /* Virtual classes */

    /** transducer virtual class. Provides a compute_robustness method. */
    class transducer {

    public:

        const trace_data *trace_data_ptr; // signal data to monitor: vector of Signal
        const map<string, double> *param_map_ptr;   //  parameter values    
        const map<string, interval> *interval_map_ptr; //  interval values    
        
        map<string, int>  signal_map;    //  maps signal name to index in trace data 

        // interval of time for which the transducer needs to provide values
        double start_time, end_time;

        // interval of time backed by the data, set by init_valid_interval()
        // (-inf, +inf) by default, for constant transducers
        double valid_start = -std::numeric_limits<double>::infinity();
        double valid_end = std::numeric_limits<double>::infinity();

        // semantics set by sat/ltr/rtr/rho above this node (only atoms use it);
        // unset: atoms use the global Signal::semantics
        bool has_local_semantics = false;
        Semantics local_semantics = Semantics::SPACE;

        // z is estimated robustness signal
        Signal z;

        transducer(): start_time(0.), end_time(0.), trace_data_ptr(NULL), param_map_ptr(NULL), interval_map_ptr(NULL) {};
        
        virtual transducer * clone() const {return NULL;};
        virtual transducer * get_child()  const {return NULL;};
        virtual transducer * get_childL()  const {return NULL;};
        virtual transducer * get_childR()  const {return NULL;}; 
        
        virtual ~transducer() {};

        // Reset z
        virtual void reset();

        // Initializes horizons
        virtual void init_horizon();

        // Interval of times at which this formula can be computed from the data alone
        virtual void init_valid_interval();

        inline void set_horizon(double s, double e) {
            start_time = s;
            end_time = e;
            init_horizon();
        }

        // set trace data 
        // TODO should be done at the constructor, parser and cloning level...
        virtual void set_trace_data_ptr(const trace_data &trace) 
        {
            trace_data_ptr= &trace;
        }
        virtual void set_param_map_ptr(const map<string, double> &map)
        {
            param_map_ptr= &map;
        }
        virtual void set_interval_map_ptr(const map<string, interval> &map)
        {
            interval_map_ptr= &map;
        }
        
        inline double get_last_data_time() const 
        {
            if (trace_data_ptr->empty())
                return 0.; // reasonable default ?
            else
                return (trace_data_ptr->back()).back().time; // TODO: last time of last signal only, really ?
        }
        // compute quantitative semantics for current data
        virtual double compute_robustness(){    
            return 0;};
        virtual double compute_lower_rob();
        virtual double compute_upper_rob();

        // get robustness map(s)
        virtual void fill_robustness_map(robustness_map_t &rob_map, int depth) {

        };

        virtual void fill_online_robustness_map(robustness_map_t &rob_map, int depth) {

        };

        // update quantitative semantics based on new data
        virtual double update_robustness();
        virtual double update_lower_rob(){return 0.;};
        virtual double update_upper_rob(){return 0.;};
                
        // get interval for which we have complete information to compute robustness
        virtual double get_end_complete();

        //TODO fix print mess
        virtual void print() const {};
        virtual void print(ostream &os) const {};
        friend std::ostream& operator<<(std::ostream& os, const transducer& t);
        string get_formula_string() const
        {
            ostringstream os;
            os << *this;
            return  os.str();
        };  
            
        //void print_trace(); 

        // looks into param_map for a parameter value - returns success
        bool get_param(const string&, double &) const;
        // same for interval_map
        bool get_interval(const string&, interval &) const;

    };

    // unary transducers (one child)
    class unary_transducer: virtual public transducer {
    public:
        unary_transducer(): transducer() {
            child = nullptr;
        };

        explicit unary_transducer(transducer *_child) :
			transducer(), child(_child) {
            // init_horizon();
        };

        void init_horizon();
        void init_valid_interval();
        void reset();

        virtual void set_trace_data_ptr(const trace_data &trace) {
            trace_data_ptr= &trace;
            child->set_trace_data_ptr(trace);
        }
        virtual void set_param_map_ptr(const map<string, double> &map) {
            param_map_ptr= &map;
            child->set_param_map_ptr(map);            
        }
        virtual void set_interval_map_ptr(const map<string, interval> &map) {
            interval_map_ptr= &map;
            child->set_interval_map_ptr(map);            
        }

        virtual transducer * get_child()  const {return child;};
        

        // update quantitative semantics based on new data
        virtual double update_robustness();
        virtual double update_lower_rob(){return 0.;};
        virtual double update_upper_rob(){return 0.;};
        
        virtual ~unary_transducer() {
            delete child;
        };

        transducer *child;

    };

    // Binary transducers
    class binary_transducer: virtual public transducer {

    public:

        binary_transducer(): transducer() {
            childL = nullptr;
            childR = nullptr;
            // init_horizon();
        };

        explicit binary_transducer(transducer *_childL,transducer *_childR) :
			transducer(), childL(_childL), childR(_childR) {
            // init_horizon();
        };

        void init_horizon();
        void init_valid_interval();
        void reset();
        
        virtual void set_trace_data_ptr(const trace_data &trace) {
            trace_data_ptr= &trace;            
            childL->set_trace_data_ptr(trace);
            childR->set_trace_data_ptr(trace);
        }

        virtual void set_param_map_ptr(const map<string, double> &map) {
            param_map_ptr= &map;
            childL->set_param_map_ptr(map);
            childR->set_param_map_ptr(map);
        }
        virtual void set_interval_map_ptr(const map<string, interval> &map) {
            interval_map_ptr= &map;
            childL->set_interval_map_ptr(map);
            childR->set_interval_map_ptr(map);
        }

        virtual transducer * get_childL()  const {return childL;};
        virtual transducer * get_childR()  const {return childR;}; 
        

        virtual ~binary_transducer() {
            delete childL;
            delete childR;
        };

        transducer *childL;
        transducer *childR;
    };



    // timed unary transducer (output depends on children output at the some time )
    class timed_unary_transducer: virtual public unary_transducer {
    public:

        interval *I;

        timed_unary_transducer():unary_transducer()  {
            I = new interval();
            // init_horizon();
        };

        timed_unary_transducer(transducer *_child): unary_transducer(_child){
            I = new interval();
            // init_horizon();
        };

        timed_unary_transducer(interval *_I, transducer *_child): unary_transducer(_child), I(_I){
            // init_horizon();
        };

        void init_horizon();
        void init_valid_interval();
        
        virtual double get_end_complete();

        virtual ~timed_unary_transducer() {
            delete I;
        };
    };

    class past_timed_unary_transducer: virtual public unary_transducer {
    public:

        interval *I;

        past_timed_unary_transducer():unary_transducer()  {
            I = new interval();
            // init_horizon();
        };

        past_timed_unary_transducer(transducer *_child): unary_transducer(_child){
            I = new interval();
            // init_horizon();
        };

        past_timed_unary_transducer(interval *_I, transducer *_child): unary_transducer(_child), I(_I){
            // init_horizon();
        };

        void init_horizon();
        void init_valid_interval();

        virtual ~past_timed_unary_transducer() {
            delete I;
        };
    };


    // timed binary transducer (output depends on children output at some time )
    class timed_binary_transducer: virtual public binary_transducer {
    public:

        interval *I;

        timed_binary_transducer():binary_transducer()  {
            I = new interval();
            // init_horizon();
        };

        timed_binary_transducer(transducer *_childL, transducer *_childR): binary_transducer(_childL, _childR){
            I = new interval();
            // init_horizon();
        };

        timed_binary_transducer( transducer *_childL, interval *_I,transducer *_childR): binary_transducer(_childL, _childR), I(_I){
            // init_horizon();
        };

        void init_horizon();
        void init_valid_interval();
        
        // TODO
        //virtual double get_end_time_complete();
        //virtual double get_end_time_complete_low();
        //virtual double get_end_time_complete_up();

        virtual ~timed_binary_transducer() {
            delete I;
        };
    };

    class past_timed_binary_transducer: virtual public binary_transducer {
    public:

        interval *I;

        past_timed_binary_transducer():binary_transducer()  {
            I = new interval();
            // init_horizon();
        };

        past_timed_binary_transducer(transducer *_childL, transducer *_childR): binary_transducer(_childL, _childR){
            I = new interval();
            // init_horizon();
        };

        past_timed_binary_transducer( transducer *_childL, interval *_I,transducer *_childR): binary_transducer(_childL, _childR), I(_I){
            // init_horizon();
        };

        void init_horizon();
        void init_valid_interval();
        
        // TODO
        //virtual double get_end_time_complete();
        //virtual double get_end_time_complete_low();
        //virtual double get_end_time_complete_up();

        virtual ~past_timed_binary_transducer() {
            delete I;
        };
    };

    /* Boolean transducers */
    class not_transducer: public unary_transducer {

    public:

        explicit not_transducer(transducer *_child):
            unary_transducer(_child) {
        };

        not_transducer* clone() const {
            transducer * child_clone= child->clone();
            return new not_transducer(child_clone);
        }

        // empty destructor: child is killed by unary_transducer destructor
        ~not_transducer() {};

        double compute_robustness();

        double compute_lower_rob();

        double compute_upper_rob();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);

        void print() const{
            print(cout);
        };

        void print(ostream &os) const {
            os << "not (";
            child->print(os);
            os << ")";
        }
        ;

    };

    class and_transducer: public binary_transducer {
    public:

        explicit and_transducer(transducer *_childL, transducer *_childR) :
            transducer(), binary_transducer(_childL, _childR)
        {
        };

        virtual and_transducer* clone() const {
            transducer * childL_clone= childL->clone();
            transducer * childR_clone= childR->clone();
            return new and_transducer(childL_clone, childR_clone);
        }

        virtual ~and_transducer() {
        }

        double compute_robustness();

        double compute_lower_rob();

        double compute_upper_rob();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);


        void print() const{
            print(cout);
        };

        virtual void print(ostream &os) const {
            childL->print(os);
            os << " and ";
            childR->print(os);
        }
        ;

    };

    class or_transducer: public binary_transducer {

    public:

        explicit or_transducer(transducer *_childL, transducer *_childR) :
            transducer(), binary_transducer(_childL, _childR){
        };

        virtual or_transducer* clone() const {
            transducer * childL_clone= childL->clone();
            transducer * childR_clone= childR->clone();
            return new or_transducer(childL_clone, childR_clone);
        };

    
        virtual ~or_transducer() {
        };

        double compute_robustness();

        double compute_lower_rob();

        double compute_upper_rob();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);

        void print() const{
            print(cout);
        };

        virtual void print(ostream &os) const {
            childL->print(os);
            os << " or ";
            childR->print(os);
        }
        ;

    };

    class implies_transducer: public binary_transducer {

    public:

        explicit implies_transducer(transducer *_childL, transducer *_childR) :
            transducer(), binary_transducer(_childL, _childR){
        };

        virtual implies_transducer * clone() const {
            transducer * childL_clone= childL->clone();
            transducer * childR_clone= childR->clone();

            return new implies_transducer(childL_clone, childR_clone);
        }

        virtual ~implies_transducer() {
        };

        double compute_robustness();

        double compute_lower_rob();

        double compute_upper_rob();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);

        void print() const{
            print(cout);
        };

        virtual void print(ostream &os) const {
            childL->print(os);
            os << " => ";
            childR->print(os);
        }
        ;

    };

    /* Temporal operators */

    class ev_transducer: public timed_unary_transducer {
    public:

        explicit ev_transducer(interval *_I, transducer *_child) :
            unary_transducer(_child),timed_unary_transducer(_I, _child)   {
        };

        virtual ev_transducer* clone() const {
            transducer * child_clone= child->clone();
            interval *Iclone = new interval(*I);
            return new ev_transducer(Iclone, child_clone);
        }

        virtual ~ev_transducer() { // child is killed by unary transducer and interval by timed_unary_transducer
        }

        double compute_robustness();
        double compute_lower_rob();
        double compute_upper_rob();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);


        void print() const{
            print(cout);
        };

        virtual void print(ostream &os) const {
            os << "ev_";
            I->print(os);
            os << " (";
            child->print(os);
            os << ")";
        }
        ;

    };

    class alw_transducer:  public timed_unary_transducer {
    public:

        explicit alw_transducer(interval *_I, transducer *_child) :
            unary_transducer(_child),timed_unary_transducer(_I, _child)   {
        };

        virtual alw_transducer* clone() const {
            transducer * child_clone= child->clone();
            interval *Iclone = new interval(*I);
            return new alw_transducer(Iclone, child_clone);
        }

        virtual ~alw_transducer() {
        }

        double compute_robustness();
        double compute_lower_rob();
        double compute_upper_rob();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);

        void print() const{
            print(cout);
        };

        virtual void print(ostream &os) const {
            os << "alw_";
            I->print(os);
            os << " (";
            child->print(os);
            os << ")";
        }

    };

    class once_transducer: public past_timed_unary_transducer {
    public:

        explicit once_transducer(interval *_I, transducer *_child) :
            unary_transducer(_child),past_timed_unary_transducer(_I, _child)   {
        };

        virtual once_transducer* clone() const {
            transducer * child_clone= child->clone();
            interval *Iclone = new interval(*I);
            return new once_transducer(Iclone, child_clone);
        }

        virtual ~once_transducer() { // child is killed by unary transducer and interval by timed_unary_transducer
        }

        double compute_robustness();
        double compute_lower_rob();
        double compute_upper_rob();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);


        void print() const{
            print(cout);
        };

        virtual void print(ostream &os) const {
            os << "once_";
            I->print(os);
            os << " (";
            child->print(os);
            os << ")";
        }
        ;

    };

    class hist_transducer: public past_timed_unary_transducer {
    public:

        explicit hist_transducer(interval *_I, transducer *_child) :
            unary_transducer(_child),past_timed_unary_transducer(_I, _child)   {
        };

        virtual hist_transducer* clone() const {
            transducer * child_clone= child->clone();
            interval *Iclone = new interval(*I);
            return new hist_transducer(Iclone, child_clone);
        }

        virtual ~hist_transducer() { // child is killed by unary transducer and interval by timed_unary_transducer
        }

        double compute_robustness();
        double compute_lower_rob();
        double compute_upper_rob();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);


        void print() const{
            print(cout);
        };

        virtual void print(ostream &os) const {
            os << "hist_";
            I->print(os);
            os << " (";
            child->print(os);
            os << ")";
        }
        ;

    };


    class until_transducer: public timed_binary_transducer {

    public:
        explicit until_transducer(transducer *_childL, interval *_I, transducer *_childR) :
			transducer(), binary_transducer(_childL, _childR), timed_binary_transducer(_childL, _I, _childR) {
        }

        virtual until_transducer* clone() const {
            transducer * childL_clone= childL->clone();
            transducer * childR_clone= childR->clone();
            interval *Iclone = new interval(*I);
            return new until_transducer(childL_clone, Iclone, childR_clone);
        }

        virtual ~until_transducer() {
        }

        double compute_robustness();
        double compute_lower_rob();
        double compute_upper_rob();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);

        void print() const{
            print(cout);
        };

        virtual void print(ostream &os) const {
            os << "(";
            childL->print(os);
            os << ") until_";
            I->print(os);
            os << " (";
            childR->print(os);
            os << ")";
        }
        ;

    };

    class since_transducer: public past_timed_binary_transducer {

    public:
        explicit since_transducer(transducer *_childL, interval *_I, transducer *_childR) :
			transducer(), binary_transducer(_childL, _childR), past_timed_binary_transducer(_childL, _I, _childR) {
        }

        virtual since_transducer* clone() const {
            transducer * childL_clone= childL->clone();
            transducer * childR_clone= childR->clone();
            interval *Iclone = new interval(*I);
            return new since_transducer(childL_clone, Iclone, childR_clone);
        }

        virtual ~since_transducer() {
        }

        double compute_robustness();
        double compute_lower_rob();
        double compute_upper_rob();

        // since of two child signals (their z, z_low or z_up), written into out
        void compute_since(Signal &out, const Signal &zL, const Signal &zR);

        // void fill_robustness_map(robustness_map_t &rob_map, int depth);

        // void fill_online_robustness_map(robustness_map_t &rob_map, int depth);

        void print() const{
            print(cout);
        };

        virtual void print(ostream &os) const {
            os << "(";
            childL->print(os);
            os << ") since_";
            I->print(os);
            os << " (";
            childR->print(os);
            os << ")";
        }
        ;

    };

    
    /* Atoms and signal expressions */
    class stl_atom: public binary_transducer {

    public:
        comparator comp;

        stl_atom(): transducer(), binary_transducer(){
            comp = comparator::GREATERTHAN;
        };

        stl_atom(transducer *_childL, comparator cp, transducer *_childR) :
            transducer(),
            binary_transducer(_childL,_childR),
            comp(cp) {
        };

        stl_atom(transducer *_childL, string cp, transducer *_childR) :
            transducer(),
            binary_transducer(_childL,_childR)
        {
            if (cp.compare("<") == 0)
                comp = comparator::LESSTHAN;
            else if (cp.compare(">") == 0)
                comp = comparator::GREATERTHAN;
            else if (cp.compare("in") == 0)
                comp = comparator::IN;
            else
                comp = comparator::EQUAL;
        }
        ;

        virtual stl_atom* clone() const {
            transducer * childL_clone= childL->clone();
            transducer * childR_clone= childR->clone();
            return new stl_atom(childL_clone, comp, childR_clone);
        };

        ~stl_atom() {
        };

        // the local semantics if set, else the global one
        Semantics effective_semantics() const {
            return has_local_semantics ? local_semantics : Signal::semantics;
        }

        void init_horizon();

        double compute_robustness();
        double compute_lower_rob();
        double compute_upper_rob();

        void fill_robustness_map(robustness_map_t &rob_map, int depth);

        void fill_online_robustness_map(robustness_map_t &rob_map, int depth);

        virtual void print(ostream &os) const {
            childL->print(os);
            switch (comp) {
            case (comparator::LESSTHAN):
                os << " < ";
                break;
            case (comparator::GREATERTHAN):
                os << " > ";
                break;
            case (comparator::EQUAL):
                os << " == ";
                break;
            case (comparator::IN):
                os << " in ";
                break;
            }

            childR->print(os);

        }

        void print() const {
            print(cout);
        }

    private:
        void compute_robustness(const Signal &left, const Signal &right, comparator comp, Signal* z);
        void compute_upper_in_robustness(const Signal &left_low, const Signal &left_up, const Signal &right_low, const Signal &right_up, Signal* z_up);
    };

    class past_transducer: public unary_transducer {

        public:

            explicit past_transducer(transducer *_child):
                transducer(), unary_transducer(_child) {
            };

            virtual past_transducer* clone() const {
                transducer * child_clone= child->clone();
                return new past_transducer(child_clone);
            }

            virtual ~past_transducer() {};

            double compute_robustness();

            // TODO
            // double compute_lower_rob();
            // double compute_upper_rob();

            // void fill_robustness_map(robustness_map_t &rob_map, int depth);

            // void fill_online_robustness_map(robustness_map_t &rob_map, int depth);


            void print() const{
                print(cout);
            };

            void print(ostream &os) const {
                os << "inv(";
                child->print(os);
                os << ")";
            }
            ;

    };

    /* Semantics operators: sat, ltr, rtr, rho */

    // sets sem on every node below t that has no local semantics yet
    void propagate_semantics(transducer *t, Semantics sem);

    // sat(phi), ltr(phi), rtr(phi), rho(phi): phi with its atoms in the BOOLEAN,
    // LEFT_TIME, RIGHT_TIME or SPACE semantics, whatever the global one.
    // The node itself passes its child's results through unchanged.
    class semantics_transducer: public unary_transducer {

        public:

            Semantics sem;

            semantics_transducer(transducer *_child, Semantics _sem):
                transducer(), unary_transducer(_child), sem(_sem) {
                has_local_semantics = true;
                local_semantics = sem;
                propagate_semantics(child, sem);
            };

            virtual semantics_transducer* clone() const {
                return new semantics_transducer(child->clone(), sem);
            }

            virtual ~semantics_transducer() {};

            double compute_robustness();
            double compute_lower_rob();
            double compute_upper_rob();

            void fill_robustness_map(robustness_map_t &rob_map, int depth);
            void fill_online_robustness_map(robustness_map_t &rob_map, int depth);

            void print() const{
                print(cout);
            };

            void print(ostream &os) const {
                switch (sem) {
                case Semantics::BOOLEAN: os << "sat("; break;
                case Semantics::LEFT_TIME: os << "ltr("; break;
                case Semantics::RIGHT_TIME: os << "rtr("; break;
                case Semantics::SPACE: os << "rho("; break;
                }
                child->print(os);
                os << ")";
            };
    };

    std::ostream& operator<<(std::ostream& os, const transducer& T);

}
#endif
