#pragma once

#include <windows.h>

#include <string>
#include <vector>

class PerformanceTimer
{
public:
    PerformanceTimer()
    {
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&liBegin);
    }

    int AddPhase(const char* strName)
    {
        for (size_t i = 0; i < phases.size(); i++) {
            if (phases[i].strName == strName) {
                return (int) i;
            }
        }

        Phase phase;
        phase.strName = strName;
        phase.nRuns = 0;
        phase.fTotal = 0.0;
        phase.fFastest = 0.0;
        phase.fSlowest = 0.0;
        phase.liStart.QuadPart = 0;
        phase.fRunning = 0;
        phases.push_back(phase);

        return (int) phases.size() - 1;
    }

    void Start(int iPhase)
    {
        Phase* ptrPhase = PhaseAt(iPhase);
        if (ptrPhase == NULL) {
            return;
        }
        QueryPerformanceCounter(&ptrPhase->liStart);
        ptrPhase->fRunning = 1;
    }

    void Stop(int iPhase)
    {
        Phase* ptrPhase = PhaseAt(iPhase);
        if (ptrPhase == NULL || !ptrPhase->fRunning) {
            return;
        }

        LARGE_INTEGER liStop;
        QueryPerformanceCounter(&liStop);
        double fMilliseconds = CounterMilliseconds(liStop.QuadPart - ptrPhase->liStart.QuadPart);

        ptrPhase->fRunning = 0;
        ptrPhase->nRuns++;
        ptrPhase->fTotal += fMilliseconds;
        if (ptrPhase->nRuns == 1 || fMilliseconds < ptrPhase->fFastest) {
            ptrPhase->fFastest = fMilliseconds;
        }
        if (fMilliseconds > ptrPhase->fSlowest) {
            ptrPhase->fSlowest = fMilliseconds;
        }
    }

    const char* PhaseName(int iPhase) const
    {
        const Phase* ptrPhase = PhaseAt(iPhase);
        return (ptrPhase != NULL) ? ptrPhase->strName.c_str() : "";
    }

    long long Runs(int iPhase) const
    {
        const Phase* ptrPhase = PhaseAt(iPhase);
        return (ptrPhase != NULL) ? ptrPhase->nRuns : 0;
    }

    double Total(int iPhase) const
    {
        const Phase* ptrPhase = PhaseAt(iPhase);
        return (ptrPhase != NULL) ? ptrPhase->fTotal : 0.0;
    }

    double Mean(int iPhase) const
    {
        const Phase* ptrPhase = PhaseAt(iPhase);
        if (ptrPhase == NULL || ptrPhase->nRuns == 0) {
            return 0.0;
        }
        return ptrPhase->fTotal / (double) ptrPhase->nRuns;
    }

    double Fastest(int iPhase) const
    {
        const Phase* ptrPhase = PhaseAt(iPhase);
        return (ptrPhase != NULL) ? ptrPhase->fFastest : 0.0;
    }

    double Slowest(int iPhase) const
    {
        const Phase* ptrPhase = PhaseAt(iPhase);
        return (ptrPhase != NULL) ? ptrPhase->fSlowest : 0.0;
    }

    int PhaseCount() const
    {
        return (int) phases.size();
    }

    double Elapsed() const
    {
        LARGE_INTEGER liNow;
        QueryPerformanceCounter(&liNow);
        return CounterMilliseconds(liNow.QuadPart - liBegin.QuadPart);
    }

    double TickMilliseconds() const
    {
        LARGE_INTEGER liOne;
        liOne.QuadPart = 1;
        return CounterMilliseconds(liOne.QuadPart);
    }

private:
    struct Phase {
        std::string strName;
        long long nRuns;
        double fTotal;
        double fFastest;
        double fSlowest;
        LARGE_INTEGER liStart;
        int fRunning;
    };

    Phase* PhaseAt(int iPhase)
    {
        if (iPhase < 0 || iPhase >= (int) phases.size()) {
            return NULL;
        }
        return &phases[(size_t) iPhase];
    }

    const Phase* PhaseAt(int iPhase) const
    {
        if (iPhase < 0 || iPhase >= (int) phases.size()) {
            return NULL;
        }
        return &phases[(size_t) iPhase];
    }

    double CounterMilliseconds(long long liTicks) const
    {
        return (double) liTicks * 1000.0 / (double) frequency.QuadPart;
    }

    std::vector<Phase> phases;
    LARGE_INTEGER frequency;
    LARGE_INTEGER liBegin;
};
