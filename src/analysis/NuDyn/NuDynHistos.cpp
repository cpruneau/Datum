/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau,   04/01/2024
 *
 * *********************************************************************/
#include "NuDynHistos.hpp"
#include <cmath>
#include "Exceptions.hpp"
#include "NameHelpers.hpp"
#include "PrintHelpers.hpp"
#include "Histogram.hpp"
#include "Profile.hpp"
#include "Configuration.hpp"
#include "Task.hpp"
#include "NameHelpers.hpp"


namespace Datum
{

  NuDynHistos::NuDynHistos()
  :
  HistogramFolder(),
  h_evt(nullptr),
  h_f1_1_evt(nullptr),
  h_f1_2_evt(nullptr),
  h_f2_11_evt(nullptr),
  h_f2_12_evt(nullptr),
  h_f2_22_evt(nullptr),
  evtName(),
  evt_nbins(0),
  evt_min(0),
  evt_max(0),
  h_F2_11_evt(nullptr),
  h_F2_12_evt(nullptr),
  h_F2_22_evt(nullptr),
  h_R2_11_evt(nullptr),
  h_R2_12_evt(nullptr),
  h_R2_22_evt(nullptr),
  h_nudyn_evt(nullptr)
  {
  for (auto & h : h_moments) h = nullptr;
  for (auto & row : h_cumulants) for (auto & h : row) h = nullptr;
  appendClassName("NuDynHistos");
  setName("NuDynHistos");
  setTitle("NuDynHistos");
  }

  NuDynHistos::NuDynHistos(const NuDynHistos & source)
  :
  HistogramFolder(source),
  h_evt(nullptr),
  h_f1_1_evt(nullptr),
  h_f1_2_evt(nullptr),
  h_f2_11_evt(nullptr),
  h_f2_12_evt(nullptr),
  h_f2_22_evt(nullptr),
  evtName(source.evtName),
  evt_nbins(source.evt_nbins),
  evt_min(source.evt_min),
  evt_max(source.evt_max),
  h_F2_11_evt(nullptr),
  h_F2_12_evt(nullptr),
  h_F2_22_evt(nullptr),
  h_R2_11_evt(nullptr),
  h_R2_12_evt(nullptr),
  h_R2_22_evt(nullptr),
  h_nudyn_evt(nullptr)
  {
  for (auto & h : h_moments) h = nullptr;
  for (auto & row : h_cumulants) for (auto & h : row) h = nullptr;
  cloneB(source);
  }

  NuDynHistos & NuDynHistos::operator=(const NuDynHistos & rhs)
  {
  if (this!=&rhs)
    {
    HistogramFolder::operator=(rhs),
    cloneB(rhs);
    evtName  = rhs.evtName;
    evt_nbins = rhs.evt_nbins;
    evt_min   = rhs.evt_min;
    evt_max   = rhs.evt_max;
    }
  return *this;
  }

  void NuDynHistos::cloneB(const NuDynHistos & source)
  {
  if (reportDebug(__FUNCTION__)) { printCR(); }
  h_evt         = histogramLike(source.h_evt);
  h_f1_1_evt    = histogramLike(source.h_f1_1_evt);
  h_f1_2_evt    = histogramLike(source.h_f1_2_evt);
  h_f2_11_evt   = histogramLike(source.h_f2_11_evt);
  h_f2_12_evt   = histogramLike(source.h_f2_12_evt);
  h_f2_22_evt   = histogramLike(source.h_f2_22_evt);
  h_F2_11_evt = histogramLike(source.h_F2_11_evt);
  h_F2_12_evt = histogramLike(source.h_F2_12_evt);
  h_F2_22_evt = histogramLike(source.h_F2_22_evt);
  h_R2_11_evt = histogramLike(source.h_R2_11_evt);
  h_R2_12_evt = histogramLike(source.h_R2_12_evt);
  h_R2_22_evt = histogramLike(source.h_R2_22_evt);
  h_nudyn_evt = histogramLike(source.h_nudyn_evt);
  for (int q=0; q<3; q++)
    {
    h_moments[q] = histogramLike(source.h_moments[q]);
    for (int c=0; c<nCumulantHistograms; c++) h_cumulants[q][c] = histogramLike(source.h_cumulants[q][c]);
    }
  }

  const char * const * NuDynHistos::momentNames()
  {
  static const char * const names[3] = { "1", "2", "net" };
  return names;
  }

  String NuDynHistos::cumulantName(int q, int c) const
  {
  static const char * const kinds[nCumulantHistograms] = { "K1", "K2", "K3", "K4", "K2K1", "K3K2", "K4K2" };
  return createName(_histogramBaseName,String(kinds[c])+"_"+momentNames()[q]);
  }


  void NuDynHistos::addDefaultConfiguration(Configuration & configuration, const String & taskName)
  {
  const String type = "HISTOGRAM";
  configuration.addProperty(createKey(taskName,type,"evtName"),  String("Mult0"));
  configuration.addProperty(createKey(taskName,type,"evt_nbins"),200);
  configuration.addProperty(createKey(taskName,type,"evt_min"),  0.0);
  configuration.addProperty(createKey(taskName,type,"evt_max"),  200.0);
  }

  void NuDynHistos::configure(const String & taskName,
                              const String & type,
                              const Configuration & configuration,
                              unsigned int index __attribute__((unused)) )
  {
  // the binning is in the HISTOGRAM group of the task, whatever the list of the folder (HISTOGRAM_1, ...)
  String objectType = type.beginsWith("HISTOGRAM") ? String("HISTOGRAM") : type;
  if (reportDebug(__FUNCTION__)) { printCR();}
  evtName   = configuration.valueString(createKey(taskName,objectType,"evtName"));
  evt_nbins = configuration.valueInt(   createKey(taskName,objectType,"evt_nbins"));
  evt_min   = configuration.valueDouble(createKey(taskName,objectType,"evt_min"));
  evt_max   = configuration.valueDouble(createKey(taskName,objectType,"evt_max"));
  }

  void NuDynHistos::create()
  {
  if (reportDebug(__FUNCTION__)) { printCR();}
  h_evt       = createHistogram(createName(_histogramBaseName,"mult"),evt_nbins,evt_min,evt_max,"M","Counts");
  h_f1_1_evt  = createProfile(createName(_histogramBaseName,"f1_1"),evt_nbins,evt_min,evt_max,"EvtClass","f_{1}^{1}");
  h_f1_2_evt  = createProfile(createName(_histogramBaseName,"f1_2"),evt_nbins,evt_min,evt_max,"EvtClass","f_{1}^{2}");
  h_f2_11_evt = createProfile(createName(_histogramBaseName,"f2_11"),evt_nbins,evt_min,evt_max,"EvtClass","f_{2}^{11}");
  h_f2_12_evt = createProfile(createName(_histogramBaseName,"f2_12"),evt_nbins,evt_min,evt_max,"EvtClass","f_{2}^{12}");
  h_f2_22_evt = createProfile(createName(_histogramBaseName,"f2_22"),evt_nbins,evt_min,evt_max,"EvtClass","f_{2}^{22}");
  static const char * const titles[3] = { "n_{1}", "n_{2}", "n_{1}-n_{2}" };
  for (int q=0; q<3; q++)
    h_moments[q] = createMomentsProfile(createName(_histogramBaseName,String("moments_")+momentNames()[q]),
                                        evt_nbins,evt_min,evt_max,"EvtClass",titles[q]);
  }

  void NuDynHistos::loadFrom(const Folder & inputFile)
  {
  if (reportDebug(__FUNCTION__)) { printCR();}
  h_evt       = importHistogram(inputFile,createName(_histogramBaseName,"mult"));
  h_f1_1_evt  = importProfile(inputFile,createName(_histogramBaseName,"f1_1"));
  h_f1_2_evt  = importProfile(inputFile,createName(_histogramBaseName,"f1_2"));
  h_f2_11_evt = importProfile(inputFile,createName(_histogramBaseName,"f2_11"));
  h_f2_12_evt = importProfile(inputFile,createName(_histogramBaseName,"f2_12"));
  h_f2_22_evt = importProfile(inputFile,createName(_histogramBaseName,"f2_22"));
  // the moments are absent from files written before they were added: the cumulants are then not computed
  for (int q=0; q<3; q++)
    h_moments[q] = importMomentsProfileIfAny(inputFile,createName(_histogramBaseName,String("moments_")+momentNames()[q]));
  if (!(h_moments[0] && h_moments[1] && h_moments[2])) for (auto & h : h_moments) h = nullptr;
  // derived histograms: present once NuDynDerivedCalculator has run
  loadDerivedFrom(inputFile);   // the derived histograms, if the file has them (all)
  }

  void NuDynHistos::fill(double mult, double n1_1, double n1_2, double n2_11, double n2_12, double n2_22)
  {
  h_evt->fill(mult);
  h_f1_1_evt->fill(mult,n1_1);
  h_f1_2_evt->fill(mult,n1_2);
  h_f2_11_evt->fill(mult,n2_11);
  h_f2_12_evt->fill(mult,n2_12);
  h_f2_22_evt->fill(mult,n2_22);
  if (hasMoments())
    {
    h_moments[0]->fill(mult,n1_1);
    h_moments[1]->fill(mult,n1_2);
    h_moments[2]->fill(mult,n1_1-n1_2);
    }
  }

  void NuDynHistos::scaleObject(double factor)
  {
  h_evt->scale(factor);
  }


  void NuDynHistos::createDerived()
  {
  if (reportDebug(__FUNCTION__)) { printCR();}
  h_F2_11_evt = createHistogram(createName(_histogramBaseName,"F2_11"), evt_nbins,evt_min,evt_max,"evtClass","F2_{11}");
  h_F2_12_evt = createHistogram(createName(_histogramBaseName,"F2_12"), evt_nbins,evt_min,evt_max,"evtClass","F2_{12}");
  h_F2_22_evt = createHistogram(createName(_histogramBaseName,"F2_22"), evt_nbins,evt_min,evt_max,"evtClass","F2_{22}");
  h_R2_11_evt = createHistogram(createName(_histogramBaseName,"R2_11"), evt_nbins,evt_min,evt_max,"evtClass","R2_{11}");
  h_R2_12_evt = createHistogram(createName(_histogramBaseName,"R2_12"), evt_nbins,evt_min,evt_max,"evtClass","R2_{12}");
  h_R2_22_evt = createHistogram(createName(_histogramBaseName,"R2_22"), evt_nbins,evt_min,evt_max,"evtClass","R2_{22}");
  h_nudyn_evt = createHistogram(createName(_histogramBaseName,"Nu_dyn"),evt_nbins,evt_min,evt_max,"evtClass","#nu_{Dyn}");
  if (!hasMoments()) return;
  static const char * const titles[nCumulantHistograms] = { "K_{1}", "K_{2}", "K_{3}", "K_{4}", "K_{2}/K_{1}", "K_{3}/K_{2}", "K_{4}/K_{2}" };
  for (int q=0; q<3; q++)
    for (int c=0; c<nCumulantHistograms; c++)
      h_cumulants[q][c] = createHistogram(cumulantName(q,c),evt_nbins,evt_min,evt_max,"evtClass",titles[c],2);   // double
}

  void NuDynHistos::loadDerivedFrom(const Folder & inputFile)
  {
  if (reportDebug(__FUNCTION__)) { printCR(); }
  importAllOrNone(inputFile,derivedHistograms());
  }

  HistogramFolder::HistogramList NuDynHistos::derivedHistograms()
  {
  HistogramList list;
  list.push_back({&h_F2_11_evt, createName(_histogramBaseName,"F2_11")});
  list.push_back({&h_F2_12_evt, createName(_histogramBaseName,"F2_12")});
  list.push_back({&h_F2_22_evt, createName(_histogramBaseName,"F2_22")});
  list.push_back({&h_R2_11_evt, createName(_histogramBaseName,"R2_11")});
  list.push_back({&h_R2_12_evt, createName(_histogramBaseName,"R2_12")});
  list.push_back({&h_R2_22_evt, createName(_histogramBaseName,"R2_22")});
  list.push_back({&h_nudyn_evt, createName(_histogramBaseName,"Nu_dyn")});
  if (hasMoments())
    for (int q=0; q<3; q++)
      for (int c=0; c<nCumulantHistograms; c++) list.push_back({&h_cumulants[q][c], cumulantName(q,c)});
  return list;
  }

  void NuDynHistos::calculateDerived()
  {
  if (!hasDerived()) throw Exception("The derived histograms were not created (createDerived())",__FUNCTION__);
  if (reportDebug(__FUNCTION__)) { printCR(); }
  calculateF2R2(h_f1_1_evt,h_f1_1_evt,h_f2_11_evt,h_F2_11_evt,h_R2_11_evt);
  calculateF2R2(h_f1_1_evt,h_f1_2_evt,h_f2_12_evt,h_F2_12_evt,h_R2_12_evt);
  calculateF2R2(h_f1_2_evt,h_f1_2_evt,h_f2_22_evt,h_F2_22_evt,h_R2_22_evt);
  calculateNudyn(h_R2_11_evt,h_R2_12_evt,h_R2_12_evt,h_R2_22_evt,h_nudyn_evt);
  if (hasMoments() && h_cumulants[0][0])
    for (int q=0; q<3; q++) calculateCumulants(q);
}

  // Cumulants K1 to K4 of a multiplicity in each bin of the event variable: the k-statistics of its moments (unbiased
  // for events of unit weight), and the ratios K2/K1, K3/K2 and K4/K2. A bin is left empty when it has too few events
  // for the cumulant (K_n needs more than n events) or when the denominator of a ratio vanishes. The bin uncertainties
  // are not computed: use sub-samples (SubSampleStatCalculator) for the statistical uncertainties of the cumulants.
  void NuDynHistos::calculateCumulants(int q)
  {
  const MomentsProfile & m = *h_moments[q];
  Histogram ** out = h_cumulants[q];
  for (int c=0; c<nCumulantHistograms; c++) out[c]->reset();
  for (unsigned int k=0; k<m.nBinsTotal(); k++)
    {
    const MATH::RunningMoments<double> & bin = m.moments(k);
    if (bin.entries()==0) continue;
    double kappa[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
    for (int order=1; order<=4; order++)
      {
      kappa[order] = bin.cumulant(order);
      if (std::isfinite(kappa[order])) out[order-1]->setBinAtGlobal(k,1,kappa[order],0.0);
      }
    auto ratio = [&](int c, double numerator, double denominator)
      {
      if (std::isfinite(numerator) && std::isfinite(denominator) && denominator!=0.0)
        out[c]->setBinAtGlobal(k,1,numerator/denominator,0.0);
      };
    ratio(4,kappa[2],kappa[1]);
    ratio(5,kappa[3],kappa[2]);
    ratio(6,kappa[4],kappa[2]);
    }
  }

} // namespace Datum

