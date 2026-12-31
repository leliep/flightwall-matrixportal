#ifndef FLIGHTWALL_TIMING_DECLARATIONS
#define FLIGHTWALL_TIMING_DECLARATIONS
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define FW_TIMING_PLANES 4
#define FW_TIMING_STRIDE 127
#define FW_TIMING_METRICS 19
#define FW_TIMING_POINTS 10
enum FwTimingMetric {
 FW_IRQ_INTERVAL,FW_OE_WINDOW,FW_HANDLER,FW_TIMER_STOP,FW_TIMER_START,
 FW_PRE_START_BLANK,FW_START_TO_OE,FW_DMA_PREPARE,FW_GDMA_START,
 FW_DMA_OBSERVED,FW_DMA_GUARD,FW_START_TO_DMA,FW_BASE_BEFORE,
 FW_BASE_AFTER,FW_MIN_BASE,FW_ESTIMATED_BASE,FW_STOPPED_COUNTER,
 FW_REQUESTED_PERIOD,FW_SAMPLE_SETUP
};
enum FwTimingPoint {
 FW_PT_START_BEFORE,FW_PT_START_AFTER,FW_PT_OE,FW_PT_DMA_PREPARE,
 FW_PT_GDMA_BEFORE,FW_PT_GDMA_AFTER,FW_PT_DMA_START,FW_PT_DMA_DONE,
 FW_PT_DMA_GUARD,FW_PT_HANDLER_DONE
};
typedef struct { uint32_t count,min,max;uint64_t total; } FwTimingStat;
typedef struct {uint32_t samples,dropped;FwTimingStat plane[FW_TIMING_PLANES][FW_TIMING_METRICS];} FwTimingSnapshot;
extern volatile uint32_t _PM_timingCountdown;
extern volatile uint8_t _PM_timingActive,_PM_timingPending;
#if defined(FW_TIMING_TESTING)
extern uint32_t fwTimingTestCycles;
static inline uint32_t fwTimingCycles(void){return fwTimingTestCycles;}
#else
static inline __attribute__((always_inline)) uint32_t fwTimingCycles(void){uint32_t v;__asm__ volatile("rsr.ccount %0":"=a"(v)::"memory");return v;}
#endif
void _PM_timingBegin(uint8_t sample,uint8_t plane,uint32_t entry,uint32_t beforeStop,uint32_t afterStop,uint32_t rawCounter,uint32_t base,uint32_t minimum);
void _PM_timingMark(uint8_t point);
void _PM_timingFinish(uint32_t baseAfter,uint32_t estimate);
int _PM_timingSnapshot(FwTimingSnapshot*out);
#ifdef FLIGHTWALL_S3_FAST_TIMER
#if (defined(FLIGHTWALL_S3_TIMER_13US) + defined(FLIGHTWALL_S3_TIMER_14US) + defined(FLIGHTWALL_S3_TIMER_15US) + defined(FLIGHTWALL_S3_TIMER_16US)) > 1
#error Select only one experimental timer minimum
#endif
#if (defined(FLIGHTWALL_S3_TIMER_13US) || defined(FLIGHTWALL_S3_TIMER_14US) || defined(FLIGHTWALL_S3_TIMER_15US) || defined(FLIGHTWALL_S3_TIMER_16US)) && !defined(FLIGHTWALL_S3_PREPARE_BEFORE_TIMER)
#error Shorter timer experiments require DMA preparation before the timer
#endif
#if defined(FLIGHTWALL_S3_TIMER_13US)
#define FW_TIMER_CALLBACK_GUARD_US 13U
#elif defined(FLIGHTWALL_S3_TIMER_14US)
#define FW_TIMER_CALLBACK_GUARD_US 14U
#elif defined(FLIGHTWALL_S3_TIMER_15US)
#define FW_TIMER_CALLBACK_GUARD_US 15U
#elif defined(FLIGHTWALL_S3_TIMER_16US)
#define FW_TIMER_CALLBACK_GUARD_US 16U
#else
#define FW_TIMER_CALLBACK_GUARD_US 18U
#endif
#define FW_TIMER_CALLBACK_GUARD_TICKS (FW_TIMER_CALLBACK_GUARD_US * 40U)
void fwFastTimerSnapshot(uint32_t* starts,uint32_t* overruns);
#endif
#ifdef __cplusplus
}
#endif

#endif // FLIGHTWALL_TIMING_DECLARATIONS

#if defined(FW_TIMING_IMPLEMENTATION) && !defined(FW_TIMING_IMPLEMENTED)
#define FW_TIMING_IMPLEMENTED
#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif
volatile uint32_t _PM_timingCountdown=FW_TIMING_STRIDE;
volatile uint8_t _PM_timingActive=0,_PM_timingPending=0;
static volatile uint32_t fwTimingSequence=0;
static volatile FwTimingSnapshot fwTimingStats;
static struct {uint8_t plane;uint32_t entry,beforeStop,afterStop,raw,base,minimum,baseAfter,estimate,setup,point[FW_TIMING_POINTS];} fwTimingCurrent;
static inline __attribute__((always_inline)) void fwTimingBarrier(void){__asm__ volatile("":::"memory");__atomic_thread_fence(__ATOMIC_SEQ_CST);}
static void IRAM_ATTR fwTimingAdd(volatile FwTimingStat*s,uint32_t v){
 if(!s->count||v<s->min)s->min=v;if(v>s->max)s->max=v;s->total+=v;++s->count;
}
void IRAM_ATTR _PM_timingBegin(uint8_t sample,uint8_t plane,uint32_t entry,uint32_t beforeStop,uint32_t afterStop,uint32_t rawCounter,uint32_t base,uint32_t minimum){
 if(_PM_timingPending){
  const uint32_t interval=entry-fwTimingCurrent.entry;
  ++fwTimingSequence;fwTimingBarrier();
  // Exclude stop/resume or stalls longer than one second at 240 MHz.
  if(interval<240000000U && fwTimingCurrent.plane<FW_TIMING_PLANES){
   volatile FwTimingStat*s=fwTimingStats.plane[fwTimingCurrent.plane];
   fwTimingAdd(s+FW_IRQ_INTERVAL,interval);
   fwTimingAdd(s+FW_OE_WINDOW,entry-fwTimingCurrent.point[FW_PT_OE]);
   fwTimingAdd(s+FW_HANDLER,fwTimingCurrent.point[FW_PT_HANDLER_DONE]-fwTimingCurrent.entry);
   fwTimingAdd(s+FW_TIMER_STOP,fwTimingCurrent.afterStop-fwTimingCurrent.beforeStop);
   fwTimingAdd(s+FW_TIMER_START,fwTimingCurrent.point[FW_PT_START_AFTER]-fwTimingCurrent.point[FW_PT_START_BEFORE]);
   fwTimingAdd(s+FW_PRE_START_BLANK,fwTimingCurrent.point[FW_PT_START_BEFORE]-fwTimingCurrent.afterStop);
   fwTimingAdd(s+FW_START_TO_OE,fwTimingCurrent.point[FW_PT_OE]-fwTimingCurrent.point[FW_PT_START_AFTER]);
   fwTimingAdd(s+FW_DMA_PREPARE,fwTimingCurrent.point[FW_PT_DMA_START]-fwTimingCurrent.point[FW_PT_DMA_PREPARE]);
   fwTimingAdd(s+FW_GDMA_START,fwTimingCurrent.point[FW_PT_GDMA_AFTER]-fwTimingCurrent.point[FW_PT_GDMA_BEFORE]);
   fwTimingAdd(s+FW_DMA_OBSERVED,fwTimingCurrent.point[FW_PT_DMA_DONE]-fwTimingCurrent.point[FW_PT_DMA_START]);
   fwTimingAdd(s+FW_DMA_GUARD,fwTimingCurrent.point[FW_PT_DMA_GUARD]-fwTimingCurrent.point[FW_PT_DMA_DONE]);
   fwTimingAdd(s+FW_START_TO_DMA,fwTimingCurrent.point[FW_PT_DMA_START]-fwTimingCurrent.point[FW_PT_START_AFTER]);
   fwTimingAdd(s+FW_BASE_BEFORE,fwTimingCurrent.base);fwTimingAdd(s+FW_BASE_AFTER,fwTimingCurrent.baseAfter);
   fwTimingAdd(s+FW_MIN_BASE,fwTimingCurrent.minimum);fwTimingAdd(s+FW_ESTIMATED_BASE,fwTimingCurrent.estimate);
   fwTimingAdd(s+FW_STOPPED_COUNTER,fwTimingCurrent.raw);
   fwTimingAdd(s+FW_REQUESTED_PERIOD,fwTimingCurrent.base<<fwTimingCurrent.plane);
   fwTimingAdd(s+FW_SAMPLE_SETUP,fwTimingCurrent.setup);++fwTimingStats.samples;
  }else ++fwTimingStats.dropped;
  fwTimingBarrier();++fwTimingSequence;_PM_timingPending=0;
 }
 _PM_timingActive=sample;
 if(sample){
  fwTimingCurrent.plane=plane;fwTimingCurrent.entry=entry;fwTimingCurrent.beforeStop=beforeStop;fwTimingCurrent.afterStop=afterStop;
  fwTimingCurrent.raw=rawCounter;fwTimingCurrent.base=base;fwTimingCurrent.minimum=minimum;
  for(uint8_t i=0;i<FW_TIMING_POINTS;++i)fwTimingCurrent.point[i]=0;
  fwTimingCurrent.setup=fwTimingCycles()-afterStop;
 }
}
void IRAM_ATTR _PM_timingMark(uint8_t point){if(point<FW_TIMING_POINTS)fwTimingCurrent.point[point]=fwTimingCycles();}
void IRAM_ATTR _PM_timingFinish(uint32_t baseAfter,uint32_t estimate){
 fwTimingCurrent.baseAfter=baseAfter;fwTimingCurrent.estimate=estimate;fwTimingCurrent.point[FW_PT_HANDLER_DONE]=fwTimingCycles();
 _PM_timingActive=0;_PM_timingPending=1;
}
int _PM_timingSnapshot(FwTimingSnapshot*out){
 if(!out)return 0;
 for(uint8_t attempt=0;attempt<8;++attempt){
  const uint32_t first=fwTimingSequence;fwTimingBarrier();if(first&1)continue;
  *out=fwTimingStats;fwTimingBarrier();if(first==fwTimingSequence)return 1;
 }
 return 0;
}
#endif
