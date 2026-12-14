/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau,   04/01/2024
 *
 * *********************************************************************/
#include "PtPtHistos.hpp"
#include <cmath>
#include "Exceptions.hpp"
#include "NameHelpers.hpp"
#include "PrintHelpers.hpp"
#include "Histogram.hpp"
#include "Profile.hpp"

namespace Datum
{

namespace
{
  typedef PtPtHistos::Polynomial Polynomial;

  Polynomial zero() { Polynomial p; p.fill(0.0); return p; }

  Polynomial product(const Polynomial & a, const Polynomial & b)
  {
  Polynomial p = zero();
  for (int i=0; i<5; i++)
    for (int j=0; i+j<5; j++) p[i+j] += a[i]*b[j];
  return p;
  }

  Polynomial combination(std::initializer_list<std::pair<double,Polynomial>> terms)
  {
  Polynomial p = zero();
  for (const auto & term : terms)
    for (int i=0; i<5; i++) p[i] += term.first*term.second[i];
  return p;
  }

  //! Mean of a profile bin; false if the bin is empty.
  bool binMean(const Profile * p, unsigned int k, double & mean)
  {
  if (!p || p->nEntries(k)==0 || !(p->sumWeights(k)>0.0)) return false;
  mean = p->sumWeightedValues(k)/p->sumWeights(k);
  return true;
  }

  void setBin(Histogram * h, unsigned int k, double value)
  {
  if (h && std::isfinite(value)) h->setBinAtGlobal(k,1,value,0.0);
  }
}

  PtPtHistos::PtPtHistos()
  :
  HistogramFolder(),
  h_evt(nullptr),
  h_f1_evt(nullptr), h_f2_evt(nullptr), h_f3_evt(nullptr), h_f4_evt(nullptr),
  h_ptReference_evt(nullptr),
  evtName(), evt_nbins(0), evt_min(0), evt_max(0), _ptReference(0.0),
  h_F1_evt(nullptr), h_F2_evt(nullptr), h_F3_evt(nullptr), h_F4_evt(nullptr),
  h_R2_evt(nullptr), h_R3_evt(nullptr), h_R4_evt(nullptr),
  h_meanPt_evt(nullptr), h_C2_evt(nullptr), h_C3_evt(nullptr), h_C4_evt(nullptr), h_K4_evt(nullptr),
  h_sqrtC2_meanPt_evt(nullptr), h_skewness_evt(nullptr), h_intensiveSkewness_evt(nullptr), h_kurtosis_evt(nullptr)
  {
  for (auto & h : h_D_evt) h = nullptr;
  for (auto & row : h_N_evt) for (auto & h : row) h = nullptr;
  appendClassName("PtPtHistos");
  setName("PtPtHistos");
  setTitle("PtPtHistos");
  }

  PtPtHistos::PtPtHistos(const PtPtHistos & source)
  :
  HistogramFolder(source),
  h_evt(nullptr),
  h_f1_evt(nullptr), h_f2_evt(nullptr), h_f3_evt(nullptr), h_f4_evt(nullptr),
  h_ptReference_evt(nullptr),
  evtName(source.evtName), evt_nbins(source.evt_nbins), evt_min(source.evt_min), evt_max(source.evt_max),
  _ptReference(source._ptReference),
  h_F1_evt(nullptr), h_F2_evt(nullptr), h_F3_evt(nullptr), h_F4_evt(nullptr),
  h_R2_evt(nullptr), h_R3_evt(nullptr), h_R4_evt(nullptr),
  h_meanPt_evt(nullptr), h_C2_evt(nullptr), h_C3_evt(nullptr), h_C4_evt(nullptr), h_K4_evt(nullptr),
  h_sqrtC2_meanPt_evt(nullptr), h_skewness_evt(nullptr), h_intensiveSkewness_evt(nullptr), h_kurtosis_evt(nullptr)
  {
  for (auto & h : h_D_evt) h = nullptr;
  for (auto & row : h_N_evt) for (auto & h : row) h = nullptr;
  cloneB(source);
  }

  PtPtHistos & PtPtHistos::operator=(const PtPtHistos & rhs)
  {
  if (this!=&rhs)
    {
    HistogramFolder::operator=(rhs);
    evtName      = rhs.evtName;
    evt_nbins    = rhs.evt_nbins;
    evt_min      = rhs.evt_min;
    evt_max      = rhs.evt_max;
    _ptReference = rhs._ptReference;
    cloneB(rhs);
    }
  return *this;
  }

  void PtPtHistos::cloneB(const PtPtHistos & source)
  {
  if (reportDebug(__FUNCTION__)) { printCR(); }
  h_evt             = histogramLike(source.h_evt);
  h_f1_evt          = histogramLike(source.h_f1_evt);
  h_f2_evt          = histogramLike(source.h_f2_evt);
  h_f3_evt          = histogramLike(source.h_f3_evt);
  h_f4_evt          = histogramLike(source.h_f4_evt);
  h_ptReference_evt = histogramLike(source.h_ptReference_evt);
  for (int n=0; n<4; n++)
    {
    h_D_evt[n] = histogramLike(source.h_D_evt[n]);
    for (int j=0; j<5; j++) h_N_evt[n][j] = histogramLike(source.h_N_evt[n][j]);
    }
  h_F1_evt = histogramLike(source.h_F1_evt);
  h_F2_evt = histogramLike(source.h_F2_evt);
  h_F3_evt = histogramLike(source.h_F3_evt);
  h_F4_evt = histogramLike(source.h_F4_evt);
  h_R2_evt = histogramLike(source.h_R2_evt);
  h_R3_evt = histogramLike(source.h_R3_evt);
  h_R4_evt = histogramLike(source.h_R4_evt);
  h_meanPt_evt            = histogramLike(source.h_meanPt_evt);
  h_C2_evt                = histogramLike(source.h_C2_evt);
  h_C3_evt                = histogramLike(source.h_C3_evt);
  h_C4_evt                = histogramLike(source.h_C4_evt);
  h_K4_evt                = histogramLike(source.h_K4_evt);
  h_sqrtC2_meanPt_evt     = histogramLike(source.h_sqrtC2_meanPt_evt);
  h_skewness_evt          = histogramLike(source.h_skewness_evt);
  h_intensiveSkewness_evt = histogramLike(source.h_intensiveSkewness_evt);
  h_kurtosis_evt          = histogramLike(source.h_kurtosis_evt);
  }

  void PtPtHistos::addDefaultConfiguration(Configuration & configuration, const String & taskName)
  {
  const String type = "HISTOGRAM";
  configuration.addProperty(createKey(taskName,type,"evtName"),     String("ALL"));
  configuration.addProperty(createKey(taskName,type,"evt_nbins"),   200);
  configuration.addProperty(createKey(taskName,type,"evt_min"),     0.0);
  configuration.addProperty(createKey(taskName,type,"evt_max"),     200.0);
  configuration.addProperty(createKey(taskName,type,"PtReference"), 0.5);   // GeV/c, close to <<pT>> for precision
  }

  void PtPtHistos::configure(const String & taskName,
                             const String & type,
                             const Configuration & configuration,
                             unsigned int index __attribute__((unused)))
  {
  // the binning is in the HISTOGRAM group of the task, whatever the list of the folder (HISTOGRAM_1, ...)
  String objectType = type.beginsWith("HISTOGRAM") ? String("HISTOGRAM") : type;
  evtName      = configuration.valueString(createKey(taskName,objectType,"evtName"));
  evt_nbins    = configuration.valueInt(   createKey(taskName,objectType,"evt_nbins"));
  evt_min      = configuration.valueDouble(createKey(taskName,objectType,"evt_min"));
  evt_max      = configuration.valueDouble(createKey(taskName,objectType,"evt_max"));
  _ptReference = configuration.valueDouble(createKey(taskName,objectType,"PtReference"),true,0.5);
  if (reportDebug(__FUNCTION__))
    {
    printCR();
    printValue(createKey(taskName,objectType,"evtName"),evtName);
    printValue(createKey(taskName,objectType,"evt_nbins"),evt_nbins);
    printValue(createKey(taskName,objectType,"evt_min"),evt_min);
    printValue(createKey(taskName,objectType,"evt_max"),evt_max);
    printValue(createKey(taskName,objectType,"PtReference"),_ptReference);
    printCR();
    }
  }

  String PtPtHistos::coefficientName(int n, int j) const
  {
  return createName(_histogramBaseName,String("N")+String(std::to_string(n).c_str())+"_"+String(std::to_string(j).c_str()));
  }

  void PtPtHistos::create()
  {
  if (reportDebug(__FUNCTION__)) { printCR();}
  const String xTitle = "EvtClass";
  h_evt    = createHistogram(createName(_histogramBaseName,"mult"),evt_nbins,evt_min,evt_max,xTitle,"Counts");
  h_f1_evt = createProfile(createName(_histogramBaseName,"n1"),evt_nbins,evt_min,evt_max,xTitle,"#LT n #GT");
  h_f2_evt = createProfile(createName(_histogramBaseName,"n2"),evt_nbins,evt_min,evt_max,xTitle,"#LT n(n-1) #GT");
  h_f3_evt = createProfile(createName(_histogramBaseName,"n3"),evt_nbins,evt_min,evt_max,xTitle,"#LT n(n-1)(n-2) #GT");
  h_f4_evt = createProfile(createName(_histogramBaseName,"n4"),evt_nbins,evt_min,evt_max,xTitle,"#LT n(n-1)(n-2)(n-3) #GT");
  h_ptReference_evt = createProfile(createName(_histogramBaseName,"PtReference"),evt_nbins,evt_min,evt_max,xTitle,"r (GeV/c)");
  for (int n=1; n<=4; n++)
    {
    const String order(std::to_string(n).c_str());
    h_D_evt[n-1] = createProfile(createName(_histogramBaseName,String("D")+order),evt_nbins,evt_min,evt_max,xTitle,
                                 String("#LT D_{")+order+"} #GT");
    for (int j=0; j<=n; j++)
      h_N_evt[n-1][j] = createProfile(coefficientName(n,j),evt_nbins,evt_min,evt_max,xTitle,
                                      String("#LT N_{")+order+"} #GT, #delta^{"+String(std::to_string(j).c_str())+"}");
    }
  }

  void PtPtHistos::loadFrom(const Folder & inputFile)
  {
  if (reportDebug(__FUNCTION__)) { printCR(); }
  h_evt    = importHistogram(inputFile,createName(_histogramBaseName,"mult"));
  h_f1_evt = importProfile(inputFile,createName(_histogramBaseName,"n1"));
  h_f2_evt = importProfile(inputFile,createName(_histogramBaseName,"n2"));
  h_f3_evt = importProfile(inputFile,createName(_histogramBaseName,"n3"));
  h_f4_evt = importProfile(inputFile,createName(_histogramBaseName,"n4"));
  h_ptReference_evt = importProfile(inputFile,createName(_histogramBaseName,"PtReference"));
  for (int n=1; n<=4; n++)
    {
    h_D_evt[n-1] = importProfile(inputFile,createName(_histogramBaseName,String("D")+String(std::to_string(n).c_str())));
    for (int j=0; j<=n; j++) h_N_evt[n-1][j] = importProfile(inputFile,coefficientName(n,j));
    }
  loadDerivedFrom(inputFile);   // the derived histograms, if the file has them (all)
  }

  void PtPtHistos::eventSums(const std::vector<double> & pt, const std::vector<double> & weights, double reference,
                             std::array<Polynomial,4> & numerators, std::array<double,4> & denominators)
  {
  if (!weights.empty() && weights.size()!=pt.size())
    throw Exception("as many weights as transverse momenta are needed","PtPtHistos::eventSums()");
  // T[a][b] = sum_i w_i^a (p_i - r)^b, 0 <= b <= a <= 4 (T[a][0] = W_a)
  double T[5][5] = {};
  for (size_t i=0; i<pt.size(); i++)
    {
    const double w = weights.empty() ? 1.0 : weights[i];
    if (w<0.0) throw Exception("negative particle weight","PtPtHistos::eventSums()");
    const double d = pt[i] - reference;
    double wa = 1.0;
    for (int a=1; a<=4; a++)
      {
      wa *= w;
      double db = 1.0;
      for (int b=0; b<=a; b++) { T[a][b] += wa*db; db *= d; }
      }
    }
  // Q_k(delta) = sum_b C(k,b) (-delta)^(k-b) T[k][b]: coefficient of delta^j (j = k-b) is C(k,b) (-1)^j T[k][b]
  static const double binomial[5][5] = { {1,0,0,0,0}, {1,1,0,0,0}, {1,2,1,0,0}, {1,3,3,1,0}, {1,4,6,4,1} };
  Polynomial Q[5];
  for (int k=1; k<=4; k++)
    {
    Q[k] = zero();
    for (int b=0; b<=k; b++)
      {
      const int j = k - b;
      Q[k][j] = binomial[k][b]*((j%2) ? -1.0 : 1.0)*T[k][b];
      }
    }
  const Polynomial Q11   = product(Q[1],Q[1]);
  const Polynomial Q111  = product(Q11,Q[1]);
  numerators[0] = Q[1];
  numerators[1] = combination({{1.0,Q11},{-1.0,Q[2]}});
  numerators[2] = combination({{1.0,Q111},{-3.0,product(Q[1],Q[2])},{2.0,Q[3]}});
  numerators[3] = combination({{1.0,product(Q111,Q[1])},{-6.0,product(Q11,Q[2])},{3.0,product(Q[2],Q[2])},
                               {8.0,product(Q[1],Q[3])},{-6.0,Q[4]}});
  const double W1 = T[1][0], W2 = T[2][0], W3 = T[3][0], W4 = T[4][0];
  denominators[0] = W1;
  denominators[1] = W1*W1 - W2;
  denominators[2] = W1*W1*W1 - 3.0*W1*W2 + 2.0*W3;
  denominators[3] = W1*W1*W1*W1 - 6.0*W1*W1*W2 + 3.0*W2*W2 + 8.0*W1*W3 - 6.0*W4;
  }

  void PtPtHistos::fill(double mult, const std::vector<double> & pt, const std::vector<double> & weights)
  {
  const double M = double(pt.size());
  h_evt->fill(mult);
  const double n2 = M*(M-1.0), n3 = n2*(M-2.0), n4 = n3*(M-3.0);
  h_f1_evt->fill(mult,M);
  h_f2_evt->fill(mult,n2);
  h_f3_evt->fill(mult,n3);
  h_f4_evt->fill(mult,n4);
  h_ptReference_evt->fill(mult,_ptReference);
  std::array<Polynomial,4> numerators;
  std::array<double,4> denominators;
  eventSums(pt,weights,_ptReference,numerators,denominators);
  for (int n=1; n<=4; n++)
    {
    if (pt.size() < size_t(n)) break;   // no distinct n-tuple: D_n = N_n = 0, the event does not count for order n
    h_D_evt[n-1]->fill(mult,denominators[n-1]);
    for (int j=0; j<=n; j++) h_N_evt[n-1][j]->fill(mult,numerators[n-1][j]);
    }
  }

  void PtPtHistos::scaleObject(double factor)
  {
  h_evt->scale(factor);
  }

  void PtPtHistos::createDerived()
  {
  if (reportStart(__FUNCTION__)) { printCR(); }
  const String xTitle = "EvtClass";
  auto make = [&](const char * name, const char * title)
    { return createHistogram(createName(_histogramBaseName,name),evt_nbins,evt_min,evt_max,xTitle,title,2); };
  h_F1_evt = make("F1","F_{1}");
  h_F2_evt = make("F2","F_{2}");
  h_F3_evt = make("F3","F_{3}");
  h_F4_evt = make("F4","F_{4}");
  h_R2_evt = make("R2","R_{2}");
  h_R3_evt = make("R3","R_{3}");
  h_R4_evt = make("R4","R_{4}");
  h_meanPt_evt            = make("meanPt","#LT#LT p_{T} #GT#GT (GeV/c)");
  h_C2_evt                = make("C2","#LT#LT #Delta p_{T,1}#Delta p_{T,2} #GT#GT");
  h_C3_evt                = make("C3","#LT#LT #Delta p_{T,1}#Delta p_{T,2}#Delta p_{T,3} #GT#GT");
  h_C4_evt                = make("C4","#LT#LT #Delta p_{T,1}#Delta p_{T,2}#Delta p_{T,3}#Delta p_{T,4} #GT#GT");
  h_K4_evt                = make("K4","#kappa_{4}");
  h_sqrtC2_meanPt_evt     = make("sqrtC2_meanPt","#sqrt{C_{2}}/#LT#LT p_{T} #GT#GT");
  h_skewness_evt          = make("skewness","C_{3}/C_{2}^{3/2}");
  h_intensiveSkewness_evt = make("intensiveSkewness","C_{3}#LT#LT p_{T} #GT#GT/C_{2}^{2}");
  h_kurtosis_evt          = make("kurtosis","#kappa_{4}/C_{2}^{2}");
  }

  void PtPtHistos::loadDerivedFrom(const Folder & inputFile)
  {
  if (reportDebug(__FUNCTION__)) { printCR(); }
  importAllOrNone(inputFile,derivedHistograms());
  }

  HistogramFolder::HistogramList PtPtHistos::derivedHistograms()
  {
  HistogramList list;
  list.push_back({&h_F1_evt, createName(_histogramBaseName,"F1")});
  list.push_back({&h_F2_evt, createName(_histogramBaseName,"F2")});
  list.push_back({&h_F3_evt, createName(_histogramBaseName,"F3")});
  list.push_back({&h_F4_evt, createName(_histogramBaseName,"F4")});
  list.push_back({&h_R2_evt, createName(_histogramBaseName,"R2")});
  list.push_back({&h_R3_evt, createName(_histogramBaseName,"R3")});
  list.push_back({&h_R4_evt, createName(_histogramBaseName,"R4")});
  list.push_back({&h_meanPt_evt,            createName(_histogramBaseName,"meanPt")});
  list.push_back({&h_C2_evt,                createName(_histogramBaseName,"C2")});
  list.push_back({&h_C3_evt,                createName(_histogramBaseName,"C3")});
  list.push_back({&h_C4_evt,                createName(_histogramBaseName,"C4")});
  list.push_back({&h_K4_evt,                createName(_histogramBaseName,"K4")});
  list.push_back({&h_sqrtC2_meanPt_evt,     createName(_histogramBaseName,"sqrtC2_meanPt")});
  list.push_back({&h_skewness_evt,          createName(_histogramBaseName,"skewness")});
  list.push_back({&h_intensiveSkewness_evt, createName(_histogramBaseName,"intensiveSkewness")});
  list.push_back({&h_kurtosis_evt,          createName(_histogramBaseName,"kurtosis")});
  return list;
  }

  void PtPtHistos::calculateDerived()
  {
  if (!hasDerived()) throw Exception("The derived histograms were not created (createDerived())",__FUNCTION__);
  if (reportDebug(__FUNCTION__)) { printCR(); }
  calculateF1(h_f1_evt, h_F1_evt);
  calculateF2R2(h_f1_evt, h_f1_evt, h_f2_evt, h_F2_evt, h_R2_evt);
  calculateF3R3(h_f1_evt, h_f1_evt, h_f1_evt,
                h_f2_evt, h_f2_evt, h_f2_evt,
                h_f3_evt, h_F3_evt, h_R3_evt);
  calculateF4R4(h_f1_evt, h_f1_evt, h_f1_evt, h_f1_evt,
                h_f2_evt, h_f2_evt, h_f2_evt, h_f2_evt, h_f2_evt, h_f2_evt,
                h_f3_evt, h_f3_evt, h_f3_evt, h_f3_evt,
                h_f4_evt, h_F4_evt, h_R4_evt);

  // pT correlators: a bin is left empty when it has no n-tuple, or the quantity is undefined there
  for (Histogram * h : { h_meanPt_evt, h_C2_evt, h_C3_evt, h_C4_evt, h_K4_evt, h_sqrtC2_meanPt_evt, h_skewness_evt,
                         h_intensiveSkewness_evt, h_kurtosis_evt }) h->reset();
  for (unsigned int k=0; k<h_D_evt[0]->nBinsTotal(); k++)
    {
    double r, D1, a0;
    if (!binMean(h_ptReference_evt,k,r) || !binMean(h_D_evt[0],k,D1) || !binMean(h_N_evt[0][0],k,a0) || !(D1>0.0))
      continue;
    // the reference must be the same for all the events merged in the bin
    const double spread = h_ptReference_evt->sumWeightedValues2(k)/h_ptReference_evt->sumWeights(k) - r*r;
    if (spread > 1.0E-12*(1.0+r*r))
      throw Exception("Events with different PtReference values were merged: the correlators cannot be computed",
                      __FUNCTION__);
    const double delta = a0/D1;          // mu - r, since N_1 = T_11 - delta W_1 and <N_1(mu)> = 0
    const double meanPt = r + delta;
    setBin(h_meanPt_evt,k,meanPt);
    double C[5];
    bool has[5] = { false, true, false, false, false };
    for (int n=2; n<=4; n++)
      {
      double D;
      if (!binMean(h_D_evt[n-1],k,D) || !(D>0.0)) continue;
      double numerator = 0.0, power = 1.0;
      bool complete = true;
      for (int j=0; j<=n; j++)
        {
        double a;
        if (!binMean(h_N_evt[n-1][j],k,a)) { complete = false; break; }
        numerator += a*power;
        power *= delta;
        }
      if (!complete) continue;
      C[n] = numerator/D;
      has[n] = true;
      }
    if (has[2])
      {
      setBin(h_C2_evt,k,C[2]);
      if (C[2]>=0.0 && meanPt!=0.0) setBin(h_sqrtC2_meanPt_evt,k,std::sqrt(C[2])/meanPt);
      }
    if (has[3])
      {
      setBin(h_C3_evt,k,C[3]);
      if (has[2] && C[2]>0.0)
        {
        setBin(h_skewness_evt,k,C[3]/std::pow(C[2],1.5));
        setBin(h_intensiveSkewness_evt,k,C[3]*meanPt/(C[2]*C[2]));
        }
      }
    if (has[4])
      {
      setBin(h_C4_evt,k,C[4]);
      if (has[2])
        {
        const double K4 = C[4] - 3.0*C[2]*C[2];
        setBin(h_K4_evt,k,K4);
        if (C[2]>0.0) setBin(h_kurtosis_evt,k,K4/(C[2]*C[2]));
        }
      }
    }
  }

} // namespace Datum
