/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau,   04/01/2024
 *
 * *********************************************************************/
#include "PtPtAnalyzer.hpp"
#include "Exceptions.hpp"
#include "PrintHelpers.hpp"
#include "NameHelpers.hpp"

namespace Datum
{

PtPtAnalyzer::PtPtAnalyzer()
:
EventProcessorHistos<PtPtHistos,1>(),
_pt(),
_weights()
{
  appendClassName("PtPtAnalyzer");
  setMinimumReportLevel(Object::kInfo);
  setName("PtPtAnalyzer");
  setTitle("PtPtAnalyzer");
}

PtPtAnalyzer::PtPtAnalyzer(const PtPtAnalyzer & source)
:
EventProcessorHistos<PtPtHistos,1>(source),
_pt(),
_weights()
{   }

PtPtAnalyzer & PtPtAnalyzer::operator=(const PtPtAnalyzer & rhs)
{
  if (this!=&rhs) EventProcessorHistos<PtPtHistos,1>::operator=(rhs);
  return *this;
}

void PtPtAnalyzer::setDefaultConfiguration()
{
  EventProcessorHistos<PtPtHistos,1>::setDefaultConfiguration();
  PtPtHistos::addDefaultConfiguration(_configuration,name());
}

void PtPtAnalyzer::execute()
{
  _taskExecuted.increment();
  Event & theEvent = event();
  if (!filterEvent(theEvent)) return;
  if (!filterParticles(theEvent))  return;
  const double mult = getEvtClassValue();
  const std::vector<bool> & acceptedEF = acceptedEventFilters();
  const std::vector<bool> & acceptedPF = acceptedParticleFilters();
  const unsigned int nef = acceptedEF.size();
  const unsigned int npf = acceptedPF.size();
  std::vector<PtPtHistos*> & folders = histograms();
  if (folders.size()<nef*npf) throw Exception("Fewer histogram folders than combinations of filters",__FUNCTION__);
  std::vector<ParticleEfficiency*> & particleEff = particleEfficiencies();
  const bool usePartEff = particleEff.size()>0;
  for (unsigned int iEventFilter=0; iEventFilter<nef; iEventFilter++)
    {
    if (!acceptedEF[iEventFilter]) continue;
    for (unsigned int iParticleFilter=0; iParticleFilter<npf; iParticleFilter++)
      {
      if (!acceptedPF[iParticleFilter]) continue;
      // particle efficiencies: one for all, one per particle filter, or one per event filter and particle filter
      ParticleEfficiency * efficiency = usePartEff ? objectFor(particleEff,iEventFilter,nef,iParticleFilter,npf,
                                                               "particle efficiencies") : nullptr;
      const std::vector<Particle*> & particles = acceptedParticles(iParticleFilter);
      _pt.clear();
      _weights.clear();
      for (Particle * particle : particles)
        {
        _pt.push_back(particle->momentum().perp());
        if (efficiency) _weights.push_back(efficiency->weight(*particle));
        }
      folders[iEventFilter*npf + iParticleFilter]->fill(mult,_pt,_weights);
      }
    }
}

} // namespace Datum
