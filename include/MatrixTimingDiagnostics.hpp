#pragma once
#include "FlightWallTiming.h"
#include "TemporaryPsram.hpp"
static const char*const matrixTimingNames[FW_TIMING_METRICS]={
 "irq_interval","oe_on_window","handler","timer_stop_call","timer_start_call",
 "blank_after_stop_to_start","timer_return_to_oe","dma_prepare_to_start","gdma_start_call",
 "dma_start_to_completion_observed","dma_post_guard","timer_return_to_dma_start","bit_zero_before",
 "bit_zero_after","minimum_bit_zero","estimated_bit_zero","timer_counter_when_stopped",
 "requested_timer_period","sample_setup_work"
};
inline double matrixTimingDivisor(unsigned metric,unsigned cpuMHz){return (metric>=FW_BASE_BEFORE&&metric<=FW_REQUESTED_PERIOD)?40.0:double(cpuMHz);}
inline double matrixTimingMean(const FwTimingSnapshot&s,unsigned p,unsigned metric,unsigned cpuMHz){
 const auto&v=s.plane[p][metric];return v.count?double(v.total)/v.count/matrixTimingDivisor(metric,cpuMHz):0;
}
inline void appendMatrixTimingJson(PsramBuffer&j,const FwTimingSnapshot&s,unsigned cpuMHz,unsigned refresh,unsigned brightness,unsigned matrixHeight=64){
 j.reserve(16384);j="{\"enabled\":true,\"schema\":1,\"sample_stride_interrupts\":127,\"sampled_interrupt_percent\":0.7874,";
 j+="\"cpu_mhz\":"+String(cpuMHz)+",\"timer_mhz\":40,\"matrix_refresh_hz\":"+String(refresh)+",\"brightness_percent\":"+String(brightness);
 j+=",\"matrix_height\":"+String(matrixHeight)+",\"row_pairs\":"+String(matrixHeight/2);
 j+=",\"samples\":"+String(s.samples)+",\"discarded_samples\":"+String(s.dropped);
#ifdef FLIGHTWALL_S3_FAST_TIMER
 uint32_t starts=0,overruns=0;fwFastTimerSnapshot(&starts,&overruns);
 j+=",\"timer_path\":\"esp32s3_ll_reset_rearm\",\"callback_guard_us\":"+String(FW_TIMER_CALLBACK_GUARD_US)+",\"timer_starts\":"+String(starts)+",\"alarms_due_before_callback_return\":"+String(overruns);
#endif
#ifdef FLIGHTWALL_S3_PREPARE_BEFORE_TIMER
 j+=",\"dma_preparation_before_timer\":true";
#endif
 j+=",\"notes\":\"Sampled ISR timestamps include observer overhead. CPU cycles measure software events, not optical LED pulses. DMA completion is observed after the counter read. timer_path identifies an experimental timer replacement when present.\",\"planes\":[";
 for(unsigned p=0;p<FW_TIMING_PLANES;++p){
  if(p)j+=",";j+="{\"plane\":"+String(p)+",\"weight\":"+String(1U<<p)+",\"metrics\":{";
  for(unsigned m=0;m<FW_TIMING_METRICS;++m){
   if(m)j+=",";j+="\"";j+=matrixTimingNames[m];j+="\":{\"count\":"+String(s.plane[p][m].count);
   const auto&v=s.plane[p][m];const double div=matrixTimingDivisor(m,cpuMHz);
   if(v.count)j+=",\"min_us\":"+String(v.min/div,3)+",\"mean_us\":"+String(matrixTimingMean(s,p,m,cpuMHz),3)+",\"max_us\":"+String(v.max/div,3);
   else j+=",\"min_us\":null,\"mean_us\":null,\"max_us\":null";
   j+="}";
  }
  j+="}}";
 }
 j+="]}";
}
static const char matrixTimingPage[] PROGMEM=R"TIMING(<!doctype html><html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>FlightWall Matrix-Timing</title><style>body{font:16px system-ui;background:#10151d;color:#eef3f8;max-width:1200px;margin:24px auto;padding:16px}table{border-collapse:collapse;width:100%;font-size:14px}td,th{border-bottom:1px solid #43505d;padding:8px;text-align:right}td:first-child,th:first-child{text-align:left}a{color:#7ee7f0}.scroll{overflow-x:auto}.hint{color:#adbdcc}</style><h1>FlightWall Matrix-Timing</h1><p id="status">Lädt…</p><p class="hint">Stichprobe: jeder 127. Treiber-Interrupt, gleichmäßig über die vier Bitplanes. Angaben: Minimum / Mittel / Maximum in µs seit Start. Die Messung selbst erzeugt Aufwand. OE-Zeiten beschreiben das Freigabesignal, keine optisch gemessenen LED-Pulse. Die Konfiguration bleibt unverändert; ein experimenteller Timerpfad wird gegebenenfalls im Status ausgewiesen.</p><div class="scroll"><table><thead><tr><th>Messgröße (µs)</th><th>P0 · Gewicht 1</th><th>P1 · Gewicht 2</th><th>P2 · Gewicht 4</th><th>P3 · Gewicht 8</th></tr></thead><tbody id="values"></tbody></table></div><p><a href="/api/matrix-timing">JSON herunterladen</a> · <a href="/status">Status</a> · <a href="/config">Konfiguration</a></p><script>
const labels={irq_interval:'Abstand der Interrupt-Eintritte',oe_on_window:'OE aktiv bis nächstem Interrupt',handler:'Handler bis Messende',timer_stop_call:'Timer Stop – Funktionsaufruf',timer_start_call:'Timer Start – Funktionsaufruf',blank_after_stop_to_start:'Pause nach Timer Stop bis Start-Aufruf',timer_return_to_oe:'Timer-Start-Rückkehr bis OE aktiv',dma_prepare_to_start:'DMA-Vorbereitung bis Start',gdma_start_call:'GDMA Start – Funktionsaufruf',dma_start_to_completion_observed:'DMA Start bis Fertig-Erkennung',dma_post_guard:'DMA-Nachlaufpause',timer_return_to_dma_start:'Timer-Start-Rückkehr bis DMA Start',bit_zero_before:'Bitplane-0-Periode vor Handler',bit_zero_after:'Bitplane-0-Periode nach Handler',minimum_bit_zero:'Untergrenze der Bitplane-0-Periode',estimated_bit_zero:'Treiber-Schätzung der Bitplane-0-Zeit',timer_counter_when_stopped:'Timer-Zähler beim Stop',requested_timer_period:'Angeforderte Timerperiode',sample_setup_work:'Zusätzliche Stichproben-Vorbereitung'};
let busy=false;async function refresh(){if(busy)return;busy=true;try{const r=await fetch('/api/matrix-timing',{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);const s=await r.json();document.getElementById('status').textContent='128×'+s.matrix_height+' · '+s.matrix_refresh_hz+' Hz · '+s.brightness_percent+' % Helligkeit · '+s.samples+' Stichproben'+(s.timer_path?' · schneller Timer · überfällige Alarme '+s.alarms_due_before_callback_return:'')+(s.dma_preparation_before_timer?' · DMA-Vorbereitung vor Timerstart':'')+' · CPU '+s.cpu_mhz+' MHz';const body=document.getElementById('values');body.replaceChildren();for(const [key,label]of Object.entries(labels)){const tr=document.createElement('tr'),heading=document.createElement('td');heading.textContent=(key==='dma_prepare_to_start'&&s.dma_preparation_before_timer)?label+' (einschließlich Timerstart)':label;tr.appendChild(heading);for(const p of s.planes){const td=document.createElement('td'),v=p.metrics[key];td.textContent=v.count?[v.min_us,v.mean_us,v.max_us].map(n=>n.toFixed(3)).join(' / '):'–';td.title=v.count+' Messungen';tr.appendChild(td)}body.appendChild(tr)}}catch(e){document.getElementById('status').textContent='Diagnose noch nicht verfügbar: '+e.message}finally{busy=false}}setInterval(refresh,5000);refresh();
</script></html>)TIMING";
