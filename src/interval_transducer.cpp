#include <transducer.h>
#include <signal_expr.h>
#include <tools.h>
#include <algorithm>
#include <math.h>
//#define DEBUG__

namespace STLRom {

    /* Interval robustness */

    // default (static): interval robustness is the same as normal robustness, with TOPs and BOTTOMs at
    // the ends 
    double transducer::compute_lower_rob(){
    #ifdef DEBUG__
        printf(">  transducer:compute_lower_rob              IN.\n");
        cout<< "start_time:" << start_time << " end_time:" << end_time << endl;
        cout << "last data time:" << get_last_data_time() << endl;
        cout << "z : " << z << endl;
    #endif

        Signal z_low(z.lower_signal);
        z_low.clear();

        double from = fmax(valid_start, start_time), to = fmin(valid_end, end_time);
        if (from > to)
            z_low.appendSample(start_time, BOTTOM);
        else {
            Signal known = z;
            known.resize(from, to);
            if (start_time < from)
                z_low.appendSample(start_time, BOTTOM);
            for (const Sample &s : known)
                z_low.appendSample(s.time, s.value, s.derivative);
            if (to < end_time)
                z_low.appendSample(to + Signal::Eps, BOTTOM);
        }
        z_low.endTime = end_time;
        
    #ifdef DEBUG__
        cout << "z_low:" << z_low << endl;
        printf( "<  transducer:compute_lower_rob              OUT.\n");
    #endif
        z_low.simplify();
        z.lower_signal = z_low.getSamplesDeque();
        return z.lower_signal.front().value;
    };

    double transducer::compute_upper_rob(){
    
    #ifdef DEBUG__
        printf( ">  transducer:compute_upper_rob              IN.\n");
        cout << "z:" << z << endl;
    #endif
        // if for some reason, z was not computed before
        if (z.empty()) // is it the best test ?
            compute_robustness();

        Signal z_up(z.upper_signal);
        z_up.clear();

        double from = fmax(valid_start, start_time), to = fmin(valid_end, end_time);
        if (from > to)
            z_up.appendSample(start_time, TOP);
        else {
            Signal known = z;
            known.resize(from, to);
            if (start_time < from)
                z_up.appendSample(start_time, TOP);
            for (const Sample &s : known)
                z_up.appendSample(s.time, s.value, s.derivative);
            if (to < end_time)
                z_up.appendSample(to + Signal::Eps, TOP);
        }
        z_up.endTime = end_time;

    #ifdef DEBUG__
        printf( "<  transducer:compute_upper_rob              OUT.\n");
    #endif
        z_up.simplify();
        z.upper_signal = z_up.getSamplesDeque();
        return z.upper_signal.front().value;
    };

    double stl_atom::compute_lower_rob(){
    #ifdef DEBUG__
        printf(">  stl_atom:compute_lower_rob              IN.\n");
        cout<< "start_time:" << start_time << " end_time:" << end_time << endl;
        cout << "last data time:" << get_last_data_time() << endl;
        cout << "z : " << z << endl;
    #endif
        Signal z_low;
        Signal childL_low, childL_up, childR_low, childR_up;
        
        switch (comp) {
            case STLRom::comparator::LESSTHAN:
                childL->compute_upper_rob();
                childR->compute_lower_rob();
                childL_up = Signal(childL->z.upper_signal);
                childL_up.endTime = childL->end_time;
                childR_low = Signal(childR->z.lower_signal);
                childR_low.endTime = childR->end_time;
                compute_robustness(childL_up, childR_low, comp, &z_low);
                break;
            case STLRom::comparator::GREATERTHAN:
                childL->compute_lower_rob();
                childR->compute_upper_rob();
                childL_low = Signal(childL->z.lower_signal);
                childL_low.endTime = childL->end_time;
                childR_up = Signal(childR->z.upper_signal);
                childR_up.endTime = childR->end_time;
                compute_robustness(childL_low, childR_up, comp, &z_low);
                break;
            case STLRom::comparator::EQUAL: // TODO what should we do?
                childL->compute_lower_rob();
                childR->compute_lower_rob();
                childL_low = Signal(childL->z.lower_signal);
                childL_low.endTime = childL->end_time;
                childR_low = Signal(childR->z.lower_signal);
                childR_low.endTime = childR->end_time;
                compute_robustness(childL_low, childR_low, comp, &z_low);
                break;
            case STLRom::comparator::IN:
                // x IN [a,b] <=> not ( x < a OR x > b )
                childL->compute_lower_rob();
                childL->compute_upper_rob();
                childR->compute_lower_rob();
                childR->compute_upper_rob();
                childL_low = Signal(childL->z.lower_signal);
                childL_low.endTime = childL->end_time;
                childL_up = Signal(childL->z.upper_signal);
                childL_up.endTime = childL->end_time;
                childR_low = Signal(childR->z.lower_signal);
                childR_low.endTime = childR->end_time;
                childR_up = Signal(childR->z.upper_signal);
                childR_up.endTime = childR->end_time;

                Signal z_lt, z_gt, z_or;
                compute_robustness(childL_low, childR_low, comparator::LESSTHAN, &z_lt);
                compute_robustness(childL_up, childR_up, comparator::GREATERTHAN, &z_gt);
                z_or.compute_or(z_lt, z_gt);            
                z_low.compute_not(z_or);
                break;
        }

        double last_data_t = get_last_data_time();
        if (end_time>last_data_t) 
        {   
            z_low.resize(start_time, last_data_t, BOTTOM);
            z_low.appendSample(last_data_t+Signal::Eps, BOTTOM, 0., false);
            z_low.endTime = end_time;
        }
        
    #ifdef DEBUG__
        cout << "z_low:" << z_low << endl;
        printf( "<  stl_atom:compute_lower_rob              OUT.\n");
    #endif
        z_low.simplify();
        z.lower_signal = z_low.getSamplesDeque();
        return z.lower_signal.front().value;
    };

    double stl_atom::compute_upper_rob(){
    #ifdef DEBUG__
        printf(">  stl_atom:compute_upper_rob              IN.\n");
        cout<< "start_time:" << start_time << " end_time:" << end_time << endl;
        cout << "last data time:" << get_last_data_time() << endl;
        cout << "z : " << z << endl;
    #endif
        Signal z_up;
        Signal childL_low, childL_up, childR_low, childR_up;

        switch (comp) {
            case STLRom::comparator::LESSTHAN:
                childL->compute_lower_rob();
                childR->compute_upper_rob();
                childL_low = Signal(childL->z.lower_signal);
                childL_low.endTime = childL->end_time;
                childR_up = Signal(childR->z.upper_signal);
                childR_up.endTime = childR->end_time;
                compute_robustness(childL_low, childR_up, comp, &z_up);
                break;
            case STLRom::comparator::GREATERTHAN:
                childL->compute_upper_rob();
                childR->compute_lower_rob();
                childL_up = Signal(childL->z.upper_signal);
                childL_up.endTime = childL->end_time;
                childR_low = Signal(childR->z.lower_signal);
                childR_low.endTime = childR->end_time;
                compute_robustness(childL_up, childR_low, comp, &z_up);
                break;
            case STLRom::comparator::EQUAL: // TODO what should we do?
                childL->compute_upper_rob();
                childR->compute_upper_rob();
                childL_up = Signal(childL->z.upper_signal);
                childL_up.endTime = childL->end_time;
                childR_up = Signal(childR->z.upper_signal);
                childR_up.endTime = childR->end_time;
                compute_robustness(childL_up, childR_up, comp, &z_up);
                break;
            case STLRom::comparator::IN:
                // x IN [a,b] <=> not ( x < a OR x > b )
                childL->compute_lower_rob();
                childL->compute_upper_rob();
                childR->compute_lower_rob();
                childR->compute_upper_rob();
                childL_low = Signal(childL->z.lower_signal);
                childL_low.endTime = childL->end_time;
                childL_up = Signal(childL->z.upper_signal);
                childL_up.endTime = childL->end_time;
                childR_low = Signal(childR->z.lower_signal);
                childR_low.endTime = childR->end_time;
                childR_up = Signal(childR->z.upper_signal);
                childR_up.endTime = childR->end_time;

                Signal childR_hat = (childR_up + childR_low) / 2;
                Signal rho_max = childR_hat - childR_low;
                Signal tmp1;
                max_signal(tmp1, childL_low-childR_hat, childR_hat-childL_up);
                min_signal(z_up, rho_max, rho_max - tmp1);
                break;
        }

        double last_data_t = get_last_data_time();
        if (end_time>last_data_t) 
        {   
            z_up.resize(start_time, last_data_t, TOP);
            z_up.appendSample(last_data_t+Signal::Eps, TOP, 0., false);
            z_up.endTime = end_time;
        }
    #ifdef DEBUG__
        cout << "z_up:" << z_up << endl;
        printf( "<  stl_atom:compute_upper_rob              OUT.\n");
    #endif
        z_up.simplify();
        z.upper_signal = z_up.getSamplesDeque();
        return z.upper_signal.front().value;
    };


    double and_transducer::compute_lower_rob(){
        #ifdef DEBUG__
        printf( ">  and_transducer:compute_lower_rob           IN.\n");
        #endif
        childL->compute_lower_rob();  
        childR->compute_lower_rob();
        Signal z_low;
        Signal childL_low(childL->z.lower_signal);
        Signal childR_low(childR->z.lower_signal);
        z_low.compute_and(childL_low,childR_low);
        z_low.resize(start_time, min(childL_low.endTime,childR_low.endTime),BOTTOM);
        if (z_low.empty())
            z_low.appendSample(start_time, BOTTOM);
        z.lower_signal = z_low.getSamplesDeque();
        #ifdef DEBUG__
        printf( "<  and_transducer:compute_lower_rob           OUT.\n");
        #endif
        return z.lower_signal.front().value;
    };

    double and_transducer::compute_upper_rob(){
        #ifdef DEBUG__
        printf( ">  and_transducer:compute_upper_rob           IN.\n");
        #endif
        childL->compute_upper_rob();
        childR->compute_upper_rob();
        Signal z_up;
        Signal childL_up(childL->z.upper_signal);
        Signal childR_up(childR->z.upper_signal);
        z_up.compute_and(childL_up,childR_up);
        z_up.resize(start_time,z_up.endTime,TOP);
        if (z_up.empty())
            z_up.appendSample(start_time,TOP);
        z.upper_signal = z_up.getSamplesDeque();
        #ifdef DEBUG__
        printf( "<  and_transducer:compute_upper_rob           OUT.\n");
        #endif
        return z.upper_signal.front().value;
    };

    double or_transducer::compute_lower_rob(){
        childL->compute_lower_rob();
        childR->compute_lower_rob();
        Signal z_low;
        Signal childL_low(childL->z.lower_signal);
        Signal childR_low(childR->z.lower_signal);
        z_low.compute_or(childL_low,childR_low);
        z_low.resize(start_time,z_low.endTime,BOTTOM);
        if (z_low.empty())
            z_low.appendSample(start_time, BOTTOM);
        z.lower_signal = z_low.getSamplesDeque();
        return z.lower_signal.front().value;
    };

    double or_transducer::compute_upper_rob(){
        childL->compute_upper_rob();
        childR->compute_upper_rob();
        Signal z_up;
        Signal childL_up(childL->z.upper_signal);
        Signal childR_up(childR->z.upper_signal);
        z_up.compute_or(childL_up,childR_up);
        z_up.resize(start_time,min(childL_up.endTime,childR_up.endTime),TOP);
        if (z_up.empty())
            z_up.appendSample(start_time,TOP);
		
        z.upper_signal = z_up.getSamplesDeque();
        return z.upper_signal.front().value;
    };

// IMPLIES transducer
    double implies_transducer::compute_lower_rob(){
        childL->compute_upper_rob();
        childR->compute_lower_rob();
        Signal z_low;
        Signal childL_up(childL->z.upper_signal);
        Signal childR_low(childR->z.lower_signal);

        Signal z1;
        z1.compute_not(childL_up);
        z_low.compute_or(z1,childR_low);
        z_low.resize(start_time,z_low.endTime,BOTTOM);

        if (z_low.empty())
            z_low.appendSample(start_time, BOTTOM);
        z.lower_signal = z_low.getSamplesDeque();
        return z.lower_signal.front().value;
    };

    double implies_transducer::compute_upper_rob(){
        childL->compute_lower_rob();
        childR->compute_upper_rob();
        Signal z_up;
        Signal childL_low(childL->z.lower_signal);
        Signal childR_up(childR->z.upper_signal);

        Signal z1;
        z1.compute_not(childL_low);
        z_up.compute_or(z1,childR_up);
        
        z_up.resize(start_time,min(z1.endTime,childR_up.endTime),TOP);
        if (z_up.empty())
            z_up.appendSample(start_time,TOP);
        z.upper_signal = z_up.getSamplesDeque();
        return z.upper_signal.front().value;
    };
    
    // NOT transducer: swap upper and lower
    double not_transducer::compute_upper_rob(){
        child->compute_lower_rob();
        Signal z_up;
        if (child->z.lower_signal.empty()) {
            z_up.appendSample(start_time,TOP);
            z.upper_signal = z_up.getSamplesDeque();
            return TOP;
        }
        Signal child_low(child->z.lower_signal);
        z_up.compute_not(child_low);
        z.upper_signal = z_up.getSamplesDeque();
        return z.upper_signal.front().value;
    }

    double not_transducer::compute_lower_rob(){
        child->compute_upper_rob();
        Signal z_low;
        if (child->z.upper_signal.empty()) {
            z_low.appendSample(start_time,BOTTOM);
            z.lower_signal = z_low.getSamplesDeque();
            return BOTTOM;
        }
        Signal child_up(child->z.upper_signal);
        z_low.compute_not(child_up);
        z.lower_signal = z_low.getSamplesDeque();
        return z.lower_signal.front().value;
    }

    // SEMANTICS operators: the child's bounds, unchanged
    double semantics_transducer::compute_lower_rob() {
        child->compute_lower_rob();
        z.lower_signal = child->z.lower_signal;
        if (z.lower_signal.empty())
            return BOTTOM;
        return z.lower_signal.front().value;
    }

    double semantics_transducer::compute_upper_rob() {
        child->compute_upper_rob();
        z.upper_signal = child->z.upper_signal;
        if (z.upper_signal.empty())
            return TOP;
        return z.upper_signal.front().value;
    }

    // EVENTUALLY
    double ev_transducer::compute_lower_rob() {
        // lower robustness for a max operator. Partial information gives a lower bound for max, so we keep it. 

#ifdef DEBUG__
        printf( ">  ev_transducer:computer_lower_rob           IN.\n");
        cout << "   I->a: " << I->begin << "   I->b: " << I->end << endl;
        cout << "   start_time:" << start_time << " end_time:" << end_time << endl;
#endif

        child->compute_lower_rob();
        Signal z_low;
        Signal child_low(child->z.lower_signal);

        // Maybe there was/is a good reason for, feels like I'll regret it        
//      if (child_low.endTime < I->begin) {
//          z_low.appendSample(start_time, BOTTOM); 
//          z.lower_signal = z_low.getSamplesDeque();
//          return BOTTOM;
//      }
    
        z_low.compute_timed_eventually(child_low, I->begin, I->end);
        // patch for deprecated robustness funcs that erase lower and upper signal (TODO?)
        z_low.lower_signal.push_back(Sample(start_time, -Signal::get_BigM(), 0));
        z_low.upper_signal.push_back(Sample(start_time, Signal::get_BigM(), 0));    
        double et =min(z_low.endTime,end_time);
        z_low.resize(start_time,max(start_time,et), BOTTOM);

        if (z_low.empty()) // why not, but can this really happen ?
            z_low.appendSample(start_time, BOTTOM); 

        z.lower_signal = z_low.getSamplesDeque();
#ifdef DEBUG__
        cout << "OUT: z.lower_signal:"<< z.lower_signal << endl;
        printf( "<  ev_transducer:computer_lower_rob           OUT.\n");
#endif
        return z.lower_signal.front().value;
    }

    double ev_transducer::compute_upper_rob() {
        // upper bound on max. Partial info can always be beaten by new samples, so can't say anything. 

#ifdef DEBUG__
        printf( ">  ev_transducer:computer_upper_rob           IN.\n");
        cout << "   I->a: " << I->begin << "   I->b: " << I->end << endl;
        cout << "   start_time:" << start_time << " end_time:" << end_time << endl;
#endif

        double a = I->begin;
        double b = I->end;

        child->compute_upper_rob();
        Signal z_up;
        Signal child_up(child->z.upper_signal);
    
//        if (child_up.endTime < a) {
//            z_up.appendSample(start_time, TOP); 
//            z.upper_signal = z_up.getSamplesDeque();
//            return TOP;
//        }

        z_up.compute_timed_eventually(child_up, a, b);
        // patch for deprecated robustness funcs that erase lower and upper signal (TODO?)
        z_up.lower_signal.push_back(Sample(start_time, -Signal::get_BigM(), 0));
        z_up.upper_signal.push_back(Sample(start_time, Signal::get_BigM(), 0));    

        // Here we remove values computed with partial data 
        double et =min(z_up.endTime-b+a,end_time);
        z_up.resize(start_time,et, 0.);

        if (z_up.empty()) 
            z_up.appendSample(start_time, TOP); 

        z.upper_signal = z_up.getSamplesDeque();
#ifdef DEBUG__
        cout << "OUT: z.upper_signal:"<< z.upper_signal << endl;
        printf( "<  ev_transducer:computer_upper_rob           OUT.\n");
#endif
        return z.upper_signal.front().value;
    }

    // ONCE
    double once_transducer::compute_lower_rob() {
        // lower robustness for a max operator. Partial information gives a lower bound for max, so we keep it. 

#ifdef DEBUG__
        printf( ">  once_transducer:computer_lower_rob           IN.\n");
        cout << "   I->a: " << I->begin << "   I->b: " << I->end << endl;
        cout << "   start_time:" << start_time << " end_time:" << end_time << endl;
#endif

        double a,b;
        if (!get_param(I->begin_str,a)) a = I->begin;
        if (!get_param(I->end_str,b)) b = I->end;

        child->compute_lower_rob(); // 

        // Maybe there was/is a good reason for, feels like I'll regret it        
//      if (child->z_low.endTime < a) {
//         z_low.appendSample(start_time, BOTTOM); 
//          return BOTTOM;
//      }
        Signal child_z_low = child->z.lower_signal;
        Signal z_low;

        child_z_low.resize(child->start_time, child->end_time);
        child_z_low.reverse();
        child_z_low.shift(b+a);

        z_low.compute_timed_eventually(child_z_low, a, b);        
        
        double et = min(z_low.endTime, end_time);
        z_low.resize(start_time, max(start_time, et));
        z_low.reverse();

        if (z_low.empty())
            z_low.appendSample(start_time, BOTTOM);

        z.lower_signal = z_low.getSamplesDeque();
#ifdef DEBUG__
        cout << "OUT: z_low:"<< z_low << endl;
        printf( "<  once_transducer:computer_lower_rob           OUT.\n");
#endif
        return z_low.front().value;
    }

    double once_transducer::compute_upper_rob() {
        // upper bound on max. Partial info can always be beaten by new samples, so can't say anything. 

#ifdef DEBUG__
        printf( ">  once_transducer:computer_upper_rob           IN.\n");
        cout << "   I->a: " << I->begin << "   I->b: " << I->end << endl;
        cout << "   start_time:" << start_time << " end_time:" << end_time << endl;
#endif

        double a,b;
        if (!get_param(I->begin_str,a)) a = I->begin;
        if (!get_param(I->end_str,b)) b = I->end;

        child->compute_upper_rob();
    
//        if (child->z_up.endTime < a) {
//            z_up.appendSample(start_time, TOP); 
//            return TOP;
//        }

        Signal child_z_up = child->z.upper_signal;
        Signal z_up;

        child_z_up.resize(child->start_time, child->end_time);
        child_z_up.reverse();
        child_z_up.shift(b+a);

        z_up.compute_timed_eventually(child_z_up, a, b);

        
        double et = min(z_up.endTime, end_time);
        z_up.resize(start_time, max(start_time, et));
        z_up.reverse();

        if (z_up.empty())
            z_up.appendSample(start_time, TOP);

        z.upper_signal = z_up.getSamplesDeque();
#ifdef DEBUG__
        cout << "OUT: z_up:"<< z_up << endl;
        printf( "<  once_transducer:computer_upper_rob           OUT.\n");
#endif
        return z_up.front().value;
    }

    // ALWAYS
    double alw_transducer::compute_lower_rob() {
        // lower bound on a min operator. Partial info cannot help here. 

#ifdef DEBUG__
        printf( ">  alw_transducer:computer_lower_rob          IN.\n");
        cout << "   I->a: " << I->begin << "   I->b: " << I->end << endl;
        cout << "   start_time:" << start_time << " end_time:" << end_time << endl;
#endif

        double a = I->begin;
        double b = I->end;

        child->compute_lower_rob();
        Signal z_low;
        Signal child_low(child->z.lower_signal);

//        if (child_low_signal.endTime < a) {
//            z_low.appendSample(start_time,BOTTOM);        
//            z.lower_signal = z_low.getSamplesDeque();
//            return BOTTOM;
//        }
    
        z_low.compute_timed_globally(child_low, a, b);
        // patch for deprecated robustness funcs that erase lower and upper signal (TODO?)
        z_low.lower_signal.push_back(Sample(start_time, -Signal::get_BigM(), 0));
        z_low.upper_signal.push_back(Sample(start_time, Signal::get_BigM(), 0));

        // Here we remove values computed with partial data 
        double et =min(z_low.endTime-b+a,end_time);
        z_low.resize(start_time,et, 0.);

        if (z_low.empty()) 
            z_low.appendSample(start_time,BOTTOM);        

        z.lower_signal = z_low.getSamplesDeque();
#ifdef DEBUG__
        printf( "OUT: z.lower_signal:");
        cout << "<  alw_transducer:computer_lower_rob           OUT."<< endl;
#endif

        return z.lower_signal.front().value;
    }

    double alw_transducer::compute_upper_rob() {
#ifdef DEBUG__
        printf( ">  alw_transducer:computer_upper_rob          IN.\n");
        cout << "   I->a: " << I->begin << "   I->b: " << I->end << endl;
        cout << "   start_time:" << start_time << " end_time:" << end_time << endl;
#endif

        double a = I->begin;
        double b = I->end;

        child->compute_upper_rob();
        Signal z_up;
        Signal child_up(child->z.upper_signal);
//        if (child_up.endTime < a) {
//            z_up.appendSample(start_time, TOP); 
//            z.upper_signal = z_up.getSamplesDeque();
//            return TOP;
//        }

        //    cout << "child_up:" << child_up << endl;
        z_up.compute_timed_globally(child_up, a, b);
        // patch for deprecated robustness funcs that erase lower and upper signal (TODO?)
        z_up.lower_signal.push_back(Sample(start_time, -Signal::get_BigM(), 0));
        z_up.upper_signal.push_back(Sample(start_time, Signal::get_BigM(), 0));
        double et =min(z_up.endTime,end_time);
        z_up.resize(start_time,max(start_time,et), 0.);

        if (z_up.empty()) 
            z_up.appendSample(start_time, TOP); 
        z.upper_signal = z_up.getSamplesDeque();
#ifdef DEBUG__
        cout << "OUT: z.upper_signal:"<< z.upper_signal << endl;
        printf( "<  alw_transducer:computer_upper_rob          OUT.\n");
#endif
        return z.upper_signal.front().value;

    }


    // HISTORICALLY
    double hist_transducer::compute_lower_rob() {
        // lower bound on a min operator. Partial info cannot help here. 

#ifdef DEBUG__
        printf( ">  hist_transducer:computer_lower_rob          IN.\n");
        cout << "   I->a: " << I->begin << "   I->b: " << I->end << endl;
        cout << "   start_time:" << start_time << " end_time:" << end_time << endl;
#endif

        double a,b;
        if (!get_param(I->begin_str,a)) a = I->begin;
        if (!get_param(I->end_str,b)) b = I->end;


        child->compute_lower_rob();

//        if (child->z_low.endTime < a) {
//            z_low.appendSample(start_time,BOTTOM);        
//            return BOTTOM;
//        }

        Signal child_z_low = child->z.lower_signal;
        Signal z_low;

        child_z_low.resize(child->start_time, child->end_time);
        child_z_low.reverse();
        child_z_low.shift(b+a);

        z_low.compute_timed_globally(child_z_low, a, b);

        
        double et = min(z_low.endTime, end_time);
        z_low.resize(start_time, max(start_time, et));
        z_low.reverse();

	
        if (z_low.empty()) 
            z_low.appendSample(start_time, BOTTOM);        

        z.lower_signal = z_low.getSamplesDeque();
#ifdef DEBUG__
        printf( "OUT: z_low:");
        cout << "<  hist_transducer:computer_lower_rob           OUT."<< endl;
#endif

        return z_low.front().value;
    }

    double hist_transducer::compute_upper_rob() {
#ifdef DEBUG__
        printf( ">  hist_transducer:computer_upper_rob          IN.\n");
        cout << "   I->a: " << I->begin << "   I->b: " << I->end << endl;
        cout << "   start_time:" << start_time << " end_time:" << end_time << endl;
#endif

        double a,b;
        if (!get_param(I->begin_str,a)) a = I->begin;
        if (!get_param(I->end_str,b)) b = I->end;


        child->compute_upper_rob();
//        if (child->z_up.endTime < a) {
//            z_up.appendSample(start_time, TOP); 
//            return TOP;
//        }

        //    cout << "child->z_up:" << child->z_up << endl;
        Signal child_z_up = child->z.upper_signal;
        Signal z_up;

        child_z_up.resize(child->start_time, child->end_time);
        child_z_up.reverse();
        child_z_up.shift(b+a);
        z_up.compute_timed_globally(child_z_up, a, b);
        double et = min(z_up.endTime, end_time);
        z_up.resize(start_time, max(start_time, et));
        z_up.reverse();

        if (z_up.empty())
            z_up.appendSample(start_time, TOP);

        z.upper_signal = z_up.getSamplesDeque();
#ifdef DEBUG__
        cout << "OUT: z_up:"<< z_up << endl;
        printf( "<  hist_transducer:computer_upper_rob          OUT.\n");
#endif
        return z_up.front().value;

    }

    // TODO the following is a super conservative implementation - (how) can we do better ?
    double until_transducer::compute_lower_rob() {

        //cout << "GETTING INTO until_transducer::compute_lower_rob" << endl;
        double a = I->begin;
        double b = I->end;
        
        if (childL->compute_lower_rob()==BOTTOM) return BOTTOM;
        if (childR->compute_lower_rob()==BOTTOM) return BOTTOM;
        Signal z_low;
        Signal childL_low(childL->z.lower_signal);
        Signal childR_low(childR->z.lower_signal);

        z_low.compute_timed_until(childL_low,childR_low, a, b);
        // patch for deprecated robustness funcs that erase lower and upper signal (TODO?)
        z_low.lower_signal.push_back(Sample(start_time, -Signal::get_BigM(), 0));
        z_low.upper_signal.push_back(Sample(start_time, Signal::get_BigM(), 0));
        double et =min(z_low.endTime,end_time);
        z_low.resize(start_time,max(start_time,et),0.);
        
        z.lower_signal = z_low.getSamplesDeque();
        if (z.lower_signal.empty())
            return BOTTOM;
        else
            return z.lower_signal.front().value;

    }

    double until_transducer::compute_upper_rob() {

        double a = I->begin;
        double b = I->end;

        if (childL->compute_upper_rob()==TOP) return TOP;
        if (childR->compute_upper_rob()==TOP) return TOP;
        Signal z_up;
        Signal childL_up(childL->z.upper_signal);
        Signal childR_up(childR->z.upper_signal);

        z_up.compute_timed_until(childL_up,childR_up, a, b);
        // patch for deprecated robustness funcs that erase lower and upper signal (TODO?)
        z_up.lower_signal.push_back(Sample(start_time, -Signal::get_BigM(), 0));
        z_up.upper_signal.push_back(Sample(start_time, Signal::get_BigM(), 0));
        double et =min(z_up.endTime-b,end_time);
        z_up.resize(start_time,max(start_time,et),0.);

        z.upper_signal = z_up.getSamplesDeque();
        if (z.upper_signal.empty())
            return TOP;
        else
            return z.upper_signal.front().value;
    }

        
    // bounds: since of the children's bounds (since only goes up when its children do), as for until
    double since_transducer::compute_lower_rob() {
        childL->compute_lower_rob();
        childR->compute_lower_rob();
        Signal z_low;
        compute_since(z_low, childL->z.lower_signal, childR->z.lower_signal);
        if (z_low.empty()) {
            z_low.appendSample(start_time, BOTTOM);
            z_low.endTime = end_time;
        }
        z.lower_signal = z_low.getSamplesDeque();
        return z.lower_signal.front().value;
    }

    double since_transducer::compute_upper_rob() {
        childL->compute_upper_rob();
        childR->compute_upper_rob();
        Signal z_up;
        compute_since(z_up, childL->z.upper_signal, childR->z.upper_signal);
        if (z_up.empty()) {
            z_up.appendSample(start_time, TOP);
            z_up.endTime = end_time;
        }
        z.upper_signal = z_up.getSamplesDeque();
        return z_up.front().value;
    }

}
