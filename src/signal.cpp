#include "signal.h"
#include "iomanip"
#include "tools.h"
#include <cfenv>
#include <vector>
#include <sstream>
#include <fenv.h>

#pragma STDC FENV_ACCESS ON


namespace STLRom {

    // Default semantics
    Semantics Signal::semantics = Semantics::SPACE;

    double Signal::BigM = 10000.;
    double Signal::Eps = 1e-10;
    double Signal::dt = std::numeric_limits<double>::infinity();

    /* 
     * class Signal member functions
     */
    Signal::Signal(double T, double V, int n) {
        beginTime=T;
        endTime=T;
        double v = bigM_clamping(V);
        push_back(Sample(T, v, 0.));
        lower_signal.push_back(Sample(T, v, 0.));
        upper_signal.push_back(Sample(T, v, 0.));
    }

    Signal::Signal(double * T, double * V, int n) {
#ifdef DEBUG__
        printf(">> Signal::Signal:                              IN." );
#endif

        beginTime=T[0];
        endTime = T[n - 1];

        if (n == 1)
            push_back(Sample(T[0], bigM_clamping(V[0]), 0.));
        else
        {
            for (int i = 0; i < n - 1; i++)
            {
                push_back(Sample(T[i], bigM_clamping(V[i]), (V[i + 1] - V[i]) / (T[i + 1] - T[i])));
            }
            push_back(Sample(T[n - 1], bigM_clamping(V[n - 1]), 0.));
        }
        lower_signal = *this;
        upper_signal = *this;

#ifdef DEBUG__
        printf("<< Signal::Signal:                            OUT." );
#endif
    }

    Signal::Signal(double * T, double * V, double * D, int n) {
        
        beginTime=T[0];
        endTime = T[n - 1];

        if (n == 1)
            push_back(Sample(T[0], bigM_clamping(V[0]), D[0]));
        else
        {
            for (int i = 0; i < n; i++)
            {
                push_back(Sample(T[i], bigM_clamping(V[i]), D[i]));
            }
        }
        lower_signal = *this;
        upper_signal = *this;
    }

	Signal::Signal(double T, double V, interval itv, int n) {
        beginTime=T;
        endTime=T;
        push_back(Sample(T, bigM_clamping(V), 0.));
        lower_signal.push_back(Sample(T, bigM_clamping(itv.begin), 0.));
        upper_signal.push_back(Sample(T, bigM_clamping(itv.end), 0.));
    }
	Signal::Signal(double * T, double * V, interval * itv, int n) {
        beginTime=T[0];
        endTime = T[n - 1];

        if (n == 1) {
            push_back(Sample(T[0], bigM_clamping(V[0]), 0.));
            lower_signal.push_back(Sample(T[0], bigM_clamping(itv[0].begin), 0.));
            upper_signal.push_back(Sample(T[0], bigM_clamping(itv[0].end), 0.));
        } else {
            for (int i = 0; i < n - 1; i++) { // TODO lower and upper derivatives more guaranteed?
                double dt = (T[i + 1] - T[i]);
                push_back(Sample(T[i], bigM_clamping(V[i]), (V[i + 1] - V[i]) / dt));
                lower_signal.push_back(Sample(T[i], bigM_clamping(itv[i].begin), (itv[i + 1].begin - itv[i].begin) / dt));
                upper_signal.push_back(Sample(T[i], bigM_clamping(itv[i].end), (itv[i + 1].end - itv[i].end) / dt));
            }
            push_back(Sample(T[n - 1], bigM_clamping(V[n - 1]), 0.));
            lower_signal.push_back(Sample(T[n - 1], bigM_clamping(itv[n - 1].begin), 0.));
            upper_signal.push_back(Sample(T[n - 1], bigM_clamping(itv[n - 1].end), 0.));
        }
    }

	Signal::Signal(double T, interval itv, int n) : Signal(T, itv.mid(), itv, n) {}

	Signal::Signal(const std::deque<Sample> &samples, double end_time) {
        int n = samples.size();

        if (n == 0) {
            beginTime = 0.;
            endTime = 0.;
            return;
        }
        
        beginTime=samples[0].time;
        endTime = fmax(end_time, samples[n - 1].time);

        if (n == 1)
            push_back(Sample(samples[0].time, bigM_clamping(samples[0].value), samples[0].derivative));
        else
        {
            for (int i = 0; i < n; i++)
            {
                push_back(Sample(samples[i].time, bigM_clamping(samples[i].value), samples[i].derivative));
            }
        }
        lower_signal = *this;
        upper_signal = *this;
    }

    void Signal::addLastSample() {
        if (endTime> back().time) {
            push_back(Sample(endTime, back().valueAt(endTime),0.));
            lower_signal.push_back(Sample(endTime, lower_signal.back().valueAt(endTime),0.));
            upper_signal.push_back(Sample(endTime, upper_signal.back().valueAt(endTime),0.));
        }
    }

    // refines a signal to a grid of step time steps
    // used for nonlinear operations on dt to get a better result
    void Signal::refine(double step) {
        if (!(step > 0.) || std::isinf(step) || empty())
            return;
        std::deque<Sample> out;
        for (auto it = begin(); it != end(); ++it) {
            out.push_back(*it);
            double t_next = (std::next(it) != end()) ? std::next(it)->time : endTime;
            double k = std::floor(it->time / step) + 1.;
            while (k * step <= it->time + ZERO_POS)
                k += 1.;

            double g = k * step;
            while (g < t_next - ZERO_POS) {
                out.push_back(Sample(g, it->valueAt(g), it->derivative));
                k += 1.;
                g = k * step;
            }
        }
        std::deque<Sample>::swap(out);
    }

    // true if every sample has zero derivative
    bool Signal::is_piecewise_constant() const {
        for (const auto& s : *this)
            if (s.derivative != 0.)
                return false;
        return true;
    }

    void Signal::appendSample(double t, double v) {
        appendSample(t,v,0.,false);
    }

    void Signal::appendConstantSample(double t, double v) {
        appendSample(t,v,0.,false);
    }

    void Signal::appendLinearSample(double t, double v) {
        appendSample(t,v,0.,true);
    }

    void Signal::appendLinearSample(double t, double v, double d) {
        appendSample(t,v,d,true);
    }

    void Signal::appendSample(double t, double v, double d)
    {
        appendSample(t,v,d,false);
    }

    void Signal::appendSample(double t, double v, double d, bool interp)
    {
        appendSample(t, v, d, interval(v, v), interval(0.), interp);
    }
    
	void Signal::appendSample(double t, double v, interval itv) {
		appendSample(t, v, 0., itv, interval(0.), false);
	}

    void Signal::appendSample(double t, double v, double d, interval itv, interval d_itv, bool interp) {

        if ((t <= endTime) && size() > 0)
        {
            return;
        }

        if (size() == 0)
        {
            push_back(Sample(t, bigM_clamping(v), d));
            lower_signal.push_back(Sample(t, bigM_clamping(itv.begin), d_itv.begin));
            upper_signal.push_back(Sample(t, bigM_clamping(itv.end), d_itv.end));
            beginTime = t;
        }
        else
        {
            if (interp)
            {   // we discard the derivative of last sample and make it so it 
                // interpolates linearly with the new one   
                back().derivative = (v - back().value) / (t - back().time);
                lower_signal.back().derivative = (itv.begin - lower_signal.back().value) / (t - lower_signal.back().time);
                upper_signal.back().derivative = (itv.end - upper_signal.back().value) / (t - upper_signal.back().time);
            }
            push_back(Sample(t, bigM_clamping(v), d));
            lower_signal.push_back(Sample(t, bigM_clamping(itv.begin), d_itv.begin));
            upper_signal.push_back(Sample(t, bigM_clamping(itv.end), d_itv.end));
        }
        endTime = t;
	}
    
	void Signal::appendLowerSample(double t, double v) {
        appendLowerSample(t, v, 0., false);
    }

	void Signal::appendLowerSample(double t, double v, double d) {
        appendLowerSample(t, v, d, false);
    }

    // add a sample to the lower bound signal. t should be st. beginTime <= t <= endTime.
    // -BigM is removed beforehand if t==beginTime.
    void Signal::appendLowerSample(double t, double v, double d, bool interp) {
        if (t < beginTime || t > endTime || (t <= lower_signal.back().time && lower_signal.size() > 1))
            return;
        if (t == beginTime && lower_signal.size() == 1 && lower_signal.front().value == -Signal::get_BigM())
            lower_signal.clear();
        if (lower_signal.size() == 0)
        {
            lower_signal.push_back(Sample(t, bigM_clamping(v), d));
        }
        else
        {
            if (interp) 
            {   // we discard the derivative of last sample and make it so it 
                // interpolates linearly with the new one   
                lower_signal.back().derivative = (v - lower_signal.back().value) / (t - lower_signal.back().time);
            }
            lower_signal.push_back(Sample(t, bigM_clamping(v), d));
        }
    }

	void Signal::appendUpperSample(double t, double v) {
        appendUpperSample(t, v, 0., false);
    }

	void Signal::appendUpperSample(double t, double v, double d) {
        appendUpperSample(t, v, d, false);
    }

    // add a sample to the upper bound signal. t should be st. beginTime <= t <= endTime.
    // BigM is removed beforehand if t==beginTime.
    void Signal::appendUpperSample(double t, double v, double d, bool interp) {
        if ((t < beginTime || t > endTime) || (t <= upper_signal.back().time && upper_signal.size() > 1))
            return;
        if (t == beginTime && upper_signal.size() == 1 && upper_signal.front().value == Signal::get_BigM())
            upper_signal.clear();
        if (upper_signal.size() == 0)
        {
            upper_signal.push_back(Sample(t, bigM_clamping(v), d));
        }
        else
        {
            if (interp) 
            {   // we discard the derivative of last sample and make it so it 
                // interpolates linearly with the new one   
                upper_signal.back().derivative = (v - upper_signal.back().value) / (t - upper_signal.back().time);
            }
            upper_signal.push_back(Sample(t, bigM_clamping(v), d));
        }
    }

    void Signal::inflate(double r) {
        this->lower_signal = *this;
        this->upper_signal = *this;
		fesetround(FE_DOWNWARD);
        for (Sample &s : this->lower_signal)
            s.value = bigM_clamping(s.value - r);
        fesetround(FE_UPWARD);
        for (Sample &s : this->upper_signal)
            s.value = bigM_clamping(s.value + r);
        fesetround(FE_TONEAREST);
    }

    //remove redundant sample (no jump and no change in derivative)
    void Signal::simplify() {
#ifdef DEBUG___
        printf(">>>Signal::simplify:                          IN." );
        cout << "IN: " << *this << endl;
#endif
        if (size() < 3)
            return;

        if (empty()) return;
        double first_time = front().time;
        push_back(front());
        pop_front();

        while (front().time == first_time && size() > 1)
            pop_front();
        
        while (front().time != first_time) {
            // FIXME : temporary fix for unexplained double time problem in eventually
            // the temporary keeps the last sample with the same time stamp
            if (fabs(back().time - front().time) < ZERO_POS ) {
                if (back().time == first_time) {
                    front().time = first_time; // additional check to avoid infinite loop
                }
                pop_back();
                push_back(front());
            }
            else if( (fabs(back().valueAt(front().time) - front().value) > ZERO_POS || fabs(back().derivative - front().derivative) > ZERO_POS)) {
                push_back(front());
            }
            pop_front();
        }

        // check last sample
        if (back().time < endTime){
            push_back(Sample(endTime, back().valueAt(endTime), 0.));
        }
#ifdef DEBUG___	
        cout << "OUT: " << *this << endl;
        printf("<<<Signal::simplify:                          OUT.\n");
#endif
    }

    // resizes signal to t_start and t_end
    // t_start < beginTime : first value is held with derivative 0
    // t_end > endTime : last value is held with derivative 0
    void Signal::resize(double t_start, double t_end) {
#ifdef DEBUG___
        printf(">>>Signal::resize:                          IN.\n" );
        cout << "to (" << t_start << ", " << t_end << ")\n"; 
        cout << "IN: " << *this << endl;
#endif
        // Sanitize inputs
        if (empty())
            return;
        
        if ( t_end<t_start-1e-14 ) {
            clear_all();
            beginTime=0.;
            endTime=0.;
            return;
        }
        else if (t_end < t_start)
            t_end = t_start;  
                 
        // if t_start after endTime
        if (t_start>=endTime) {
            double v = back().valueAt(endTime);
            double v_low = lower_signal.back().valueAt(endTime);
            double v_up = upper_signal.back().valueAt(endTime);
            clear_all();
            push_front(Sample(t_start, v, 0.));
            lower_signal.push_front(Sample(t_start, v_low, 0.));
            upper_signal.push_front(Sample(t_start, v_up, 0.));
        } 
        // if t_end before beginTime
        else if (t_end<beginTime) {
            double v = front().value;
            double v_low = lower_signal.front().value;
            double v_up = upper_signal.front().value;
            clear_all();
            push_front(Sample(t_start, v, 0.));    
            lower_signal.push_front(Sample(t_start, v_low, 0.));
            upper_signal.push_front(Sample(t_start, v_up, 0.));      
        }
        else {
            //trim or extend front of signal: before the data, hold the first value
            Sample first(t_start, front().value, 0.);
            Sample first_low(t_start, lower_signal.front().value, 0.);
            Sample first_up(t_start, upper_signal.front().value, 0.);
            while(!empty() && front().time < t_start) 
            {    
                first = front();
                pop_front();        
            }

            while(!lower_signal.empty() && lower_signal.front().time < t_start) {
                first_low = lower_signal.front();
                lower_signal.pop_front();
            }
            while(!upper_signal.empty() && upper_signal.front().time < t_start) {
                first_up = upper_signal.front();
                upper_signal.pop_front();
            }
            
            // All samples were before t_start: the last one still covers it
            if (empty() || fabs(front().time - t_start) > ZERO_POS) {
                Sample new_front = Sample(t_start, first.valueAt(t_start), first.derivative);
                push_front(new_front);
            }
            // within rounding of t_start: move it there, so no sample sits outside [begin, end]
            else front().time = t_start;
            if (lower_signal.empty() || fabs(lower_signal.front().time - t_start) > ZERO_POS) {
                Sample new_front = Sample(t_start, first_low.valueAt(t_start), first_low.derivative);
                lower_signal.push_front(new_front);
            }
            else lower_signal.front().time = t_start;
            if (upper_signal.empty() || fabs(upper_signal.front().time - t_start) > ZERO_POS) {
                Sample new_front = Sample(t_start, first_up.valueAt(t_start), first_up.derivative);
                upper_signal.push_front(new_front);
            }
            else upper_signal.front().time = t_start;
            //trim or extend end of signal
            // Keep one sample: it can sit just after t_end through rounding
            while(size() > 1 && t_end<back().time) pop_back();
            while(size() > 1 && t_end<lower_signal.back().time) lower_signal.pop_back();
            while(size() > 1 && t_end<upper_signal.back().time) upper_signal.pop_back();

            if (t_end > endTime + ZERO_POS) {
                if (back().time < endTime - ZERO_POS)
                    push_back(Sample(endTime, back().valueAt(endTime), 0.));
                else
                    back().derivative = 0.;
                if (lower_signal.back().time < endTime - ZERO_POS)
                    lower_signal.push_back(Sample(endTime, lower_signal.back().valueAt(endTime), 0.));
                else
                    lower_signal.back().derivative = 0.;
                if (upper_signal.back().time < endTime - ZERO_POS)
                    upper_signal.push_back(Sample(endTime, upper_signal.back().valueAt(endTime), 0.));
                else
                    upper_signal.back().derivative = 0.;
            }
        }
        beginTime = t_start;
        endTime = t_end;
#ifdef DEBUG___	
        cout << "OUT: " << *this << endl;
        printf("<<<Signal::resize:                          OUT.\n");
#endif
    }
    
    // Resize signal to begin at time t_start and end at time t_end, with value v between endTime and t_end
    void Signal::resize(double t_start, double t_end, double v) {
        resize(t_start, t_end);
        //extend back of signal if needed
        v = bigM_clamping(v);
        if (empty()) {
            push_back(Sample(t_start, v, 0));
            lower_signal.push_back(Sample(t_start, v, 0));
            upper_signal.push_back(Sample(t_start, v, 0));
        } else {
            if(endTime < t_end) {
                if (back().value != v || back().derivative != 0.) {
                    push_back(Sample(endTime, v, 0));
                    lower_signal.push_back(Sample(endTime, v, 0));
                    upper_signal.push_back(Sample(endTime, v, 0));
                }
            }
        }
        beginTime = t_start;
        endTime = t_end;
    }

    void Signal::shift(double a) {
        Signal::iterator i;

        beginTime=beginTime + a;
        endTime=endTime + a;

        for(i = begin(); i != end(); i++) {
            i->time=i->time + a;
        }
        for(i = lower_signal.begin(); i != lower_signal.end(); i++) {
            i->time=i->time + a;
        }
        for(i = upper_signal.begin(); i != upper_signal.end(); i++) {
            i->time=i->time + a;
        }
    }

    void Signal::reverse() {
        if (empty()) return;

        double T = beginTime + endTime;

        if(fabs(back().time - endTime) > ZERO_POS) {
            push_back(Sample(endTime, back().valueAt(endTime), back().derivative));
            lower_signal.push_back(Sample(endTime, lower_signal.back().valueAt(endTime), lower_signal.back().derivative));
            upper_signal.push_back(Sample(endTime, upper_signal.back().valueAt(endTime), upper_signal.back().derivative));
        }

        std::reverse(begin(), end());
        std::reverse(lower_signal.begin(), lower_signal.end());
        std::reverse(upper_signal.begin(), upper_signal.end());

        for (Signal::iterator i = begin(); i != end(); ++i) {
            i->time = T - i->time;
        }
        for (Signal::iterator i = lower_signal.begin(); i != lower_signal.end(); ++i) {
            i->time = T - i->time;
        }
        for (Signal::iterator i = upper_signal.begin(); i != upper_signal.end(); ++i) {
            i->time = T - i->time;
        }

        if (size() > 1) {
            for (size_t idx = 0; idx + 1 < size(); ++idx) {
                Sample &next = (*this)[idx + 1];
                (*this)[idx].value = next.value + next.derivative * (next.time - (*this)[idx].time);
                (*this)[idx].derivative = -next.derivative;
            }
        }
        back().derivative = -back().derivative;
        if (lower_signal.size() > 1) {
            for (size_t idx = 0; idx + 1 < lower_signal.size(); ++idx) {
                Sample &next = (lower_signal)[idx + 1];
                (lower_signal)[idx].value = next.value + next.derivative * (next.time - (lower_signal)[idx].time);
                (lower_signal)[idx].derivative = -next.derivative;
            }
        }
        lower_signal.back().derivative = -lower_signal.back().derivative;
        if (upper_signal.size() > 1) {
            for (size_t idx = 0; idx + 1 < upper_signal.size(); ++idx) {
                Sample &next = (upper_signal)[idx + 1];
                (upper_signal)[idx].value = next.value + next.derivative * (next.time - (upper_signal)[idx].time);
                (upper_signal)[idx].derivative = -next.derivative;
            }
        }
        upper_signal.back().derivative = -upper_signal.back().derivative;

    }
    
    // TODO also write and read lower and upper signal
    void Signal::read_from_file(const string& filename)
    {
        std::ifstream file(filename);
        if (!file.is_open()) {
            throw std::invalid_argument("signal file " + filename + " not found");
        }
        
        clear_all();

        std::string line;
        while(std::getline(file, line)) {
            if (line.empty()) continue;

            std::stringstream ss(line);
            string token;
            vector<double> row;

            while (std::getline(ss, token, ',')) row.push_back(std::stod(token));

            int row_size = row.size();

            if (row_size != 2 && row_size != 3) {
                throw std::invalid_argument("Invalid signal format in file " + filename);
            }

            if (row_size == 2) {
                appendSample(row[0], bigM_clamping(row[1]));
            } else {
                appendSample(row[0], bigM_clamping(row[1]), row[2]);
            }

        }
    }

    // TODO also write and read lower and upper signal
    void Signal::write_to_file(const string& filename) const
    {
        std::ofstream file(filename);
        if (!file.is_open()) {
            throw std::invalid_argument("Could not open file " + filename + " for writing");
        }

        if (this->empty()) {
            return;
        }

        for (const auto& sample : *this) {
            file << std::setprecision (15) << sample.time << "," << sample.value << "," << sample.derivative << "\n";
        }

        if (back().time < endTime)
            file << endTime << "," << back().valueAt(endTime) << ",0\n"; // FIXME: is 0 derivative correct here ?
    }
    

    // TO TEST
	bool Signal::operator==(const Signal& that) const {
        if (beginTime != that.beginTime || endTime != that.endTime) {
            return false;
        }

        auto i1 = cbegin();
        for (auto i2 : that) {
            if (i1 == cend() || *i1 != i2) {
                return false;
            }
            i1++;
        }
        if (i1 != cend())
            return false;

        i1 = lower_signal.cbegin();
        for (auto i2 : that.lower_signal) {
            if (i1 == lower_signal.cend() || *i1 != i2) {
                return false;
            }
            i1++;
        }
        if (i1 != lower_signal.cend())
            return false;

        i1 = upper_signal.cbegin();
        for (auto i2 : that.upper_signal) {
            if (i1 == upper_signal.cend() || *i1 != i2) {
                return false;
            }
            i1++;
        }
        if (i1 != upper_signal.cend())
            return false;

        return true;
    }


	bool Signal::operator!=(const Signal& that) const {
        return !(*this == that);
    }

    Signal Signal::operator+(const Signal& that) const {
        // Addition of two signals defined on the intersection of time domains.
        // TODO Compute on the union of time domains?
        Signal result;
    	merge_signals_with_op(result, *this, that, [](double a, double b){return a + b;}, [](double, double, double dL, double dR){return dL + dR;}, false);
        fesetround(FE_DOWNWARD);
        Signal low(lower_signal, endTime);
        Signal t_low(that.lower_signal, that.endTime);
        Signal r_low(result.lower_signal);
        r_low.clear();
    	merge_signals_with_op(r_low, low, t_low, [](double a, double b){return a + b;}, [](double, double, double dL, double dR){return dL + dR;}, false);
        r_low.simplify();
        result.lower_signal = r_low.getSamplesDeque();
        fesetround(FE_UPWARD);
        Signal up(upper_signal, endTime);
        Signal t_up(that.upper_signal, that.endTime);
        Signal r_up(result.upper_signal);
        r_up.clear();
    	merge_signals_with_op(r_up, up, t_up, [](double a, double b){return a + b;}, [](double, double, double dL, double dR){return dL + dR;}, false);
        r_up.simplify();
        result.upper_signal = r_up.getSamplesDeque();
        fesetround(FE_TONEAREST);
        result.simplify();
        return result;
    }

    Signal Signal::operator-(const Signal& that) const {
        return *this + (that * -1.);
    }

	Signal Signal::operator*(double p) const {
        Signal result = Signal();
        for (const Sample &s : *this) {
            result.appendSample(s.time, bigM_clamping(p*s.value), p*s.derivative);
        }
        // remove default bounds equal to signal value
        result.clear_bounds();
        if (p >= 0) {
            fesetround(FE_DOWNWARD);
            for (const Sample &s : lower_signal) {
                result.lower_signal.push_back(Sample(s.time, std::min(p*s.value, BigM), p*s.derivative));
            }
            fesetround(FE_UPWARD);
            for (const Sample &s : upper_signal) {
                result.upper_signal.push_back(Sample(s.time, std::min(p*s.value, BigM), p*s.derivative));
            }
        } else {
            fesetround(FE_DOWNWARD);
            for (const Sample &s : upper_signal) {
                result.lower_signal.push_back(Sample(s.time, std::max(p*s.value, -BigM), p*s.derivative));
            }
            fesetround(FE_UPWARD);
            for (const Sample &s : lower_signal) {
                result.upper_signal.push_back(Sample(s.time, std::max(p*s.value, -BigM), p*s.derivative));
            }
        }
        fesetround(FE_TONEAREST);
        return result;
    }

	Signal Signal::operator/(double p) const {
        return *this * (1/p);
    }


    /*
     * friend functions
     */
    std::ostream & operator<<(std::ostream & out, const Point & point) {
        out <<"time: " << point.time << " value: " << point.value ;
        return out;
    }

    std::ostream & operator<<(std::ostream & out, const Sample & sample) {

        out << "time: " << std::setprecision(4) << std::setw(10) << sample.time; 
        out << "  value: " << std::setprecision(4) << std::setw(10)  << sample.value; 
        out << "  derivative: " << std::setprecision(4) << std::setw(10)  << sample.derivative;
        return out;
    }

    std::ostream & operator<<(std::ostream & out, const Sequence & M) {
        Sequence::const_iterator i;

        if(M.empty()) return out << "EMPTY" << std::endl;

        for(i = M.begin(); i != M.end(); i++) {
            out << *i << std::endl;
        }
        return out;
    }

    std::ostream & operator<<(std::ostream & out, const Signal & y) {
        Signal::const_iterator i;

        if(y.empty()) return out << "Empty Signal." << std::endl;
        
        out << "begin_time: " << y.beginTime;
        out << "  end_time: " << y.endTime <<  std::endl;
        
        for(i = y.begin(); i != y.end(); i++) {
            out << *i << std::endl;
        }
        out << "lower signal: " << endl;
        for(i = y.lower_signal.begin(); i != y.lower_signal.end(); i++) {
            out << *i << std::endl;
        }
        out << "upper signal: " << endl;
        for(i = y.upper_signal.begin(); i != y.upper_signal.end(); i++) {
            out << *i << std::endl;
        }
        return out;
    }

}
