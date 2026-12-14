/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
#include "JetHistos.hpp"
#include <cmath>
#include <limits>
#include "Exceptions.hpp"
#include "NameHelpers.hpp"
#include "PrintHelpers.hpp"
#include "Histogram.hpp"
#include "Profile.hpp"
#include "Particle.hpp"

namespace Datum
{

namespace
{
const char * kClass[3] = {"c", "cPos", "cNeg"};
const char * kClassTitle[3] = {"", "^{+}", "^{-}"};
const char * kMomentName[JetHistos::kMoments] = {"mult", "multPos", "multNeg", "mult0", "f2", "f2Pos", "f2Neg", "f20",
                                                  "posNeg", "pos0", "neg0", "netQ", "netQ2",
                                                  "jetCharge", "jetCharge2", "mass"};
const char * kMomentTitle[JetHistos::kMoments] = {"<N>", "<N_{+}>", "<N_{-}>", "<N_{0}>", "<N(N-1)>",
                                                   "<N_{+}(N_{+}-1)>", "<N_{-}(N_{-}-1)>", "<N_{0}(N_{0}-1)>",
                                                   "<N_{+}N_{-}>", "<N_{+}N_{0}>", "<N_{-}N_{0}>", "<Q>", "<Q^{2}>",
                                                   "<Q_{#kappa}>", "<Q_{#kappa}^{2}>", "<m_{jet}>"};
const char * kDerivedName[JetHistos::kDerived] = {"var", "varPos", "varNeg", "var0", "varNetQ",
                                                   "F2", "F2Pos", "F2Neg", "F20", "F2PosNeg", "F2Pos0", "F2Neg0",
                                                   "R2PosPos", "R2NegNeg", "R2PosNeg", "nuDyn"};
const char * kDerivedTitle[JetHistos::kDerived] = {"Var(N)", "Var(N_{+})", "Var(N_{-})", "Var(N_{0})", "Var(Q)",
                                                    "F_{2}", "F_{2}^{++}", "F_{2}^{--}", "F_{2}^{00}", "F_{2}^{+-}",
                                                    "F_{2}^{+0}", "F_{2}^{-0}", "R_{2}^{++}", "R_{2}^{--}", "R_{2}^{+-}",
                                                    "#nu_{dyn}"};
const char * kRegionPrefix[JetHistos::kRegions] = {"", "ue_", "corr_"};
const char * kRegionTitle[JetHistos::kRegions] = {"", " (UE)", " (jet - UE)"};
//! The moments of N+, N- and N0 (and of N, Q) of a jet or a cone, in the order of JetHistos::Moment.
void matchedValues(double nPos, double nNeg, double n0, double v[JetHistos::kMatched])
{
  const double n = nPos + nNeg + n0, q = nPos - nNeg;
  v[JetHistos::kMult] = n;            v[JetHistos::kMultPos] = nPos;             v[JetHistos::kMultNeg] = nNeg;
  v[JetHistos::kMult0] = n0;          v[JetHistos::kF2] = n*(n-1.0);             v[JetHistos::kF2Pos] = nPos*(nPos-1.0);
  v[JetHistos::kF2Neg] = nNeg*(nNeg-1.0);  v[JetHistos::kF20] = n0*(n0-1.0);    v[JetHistos::kPosNeg] = nPos*nNeg;
  v[JetHistos::kPos0] = nPos*n0;      v[JetHistos::kNeg0] = nNeg*n0;             v[JetHistos::kNetQ] = q;
  v[JetHistos::kNetQ2] = q*q;
}
const char * kAxisSuffix[JetHistos::kAxes] = {"_vsPt", "_vsMult"};
} // namespace

JetHistos::JetHistos()
:
HistogramFolder(),
nJets_nbins(20), nJets_max(20.0),
sumPt_nbins(100), sumPt_max(200.0),
nCones_nbins(5), nCones_max(5.0),
pt_nbins(100), pt_min(0.0), pt_max(100.0),
eta_nbins(20), eta_min(-1.0), eta_max(1.0),
phi_nbins(36),
mass_nbins(50), mass_max(50.0),
mult_nbins(50), mult_max(50.0),
netQ_nbins(40), netQ_max(20.0),
jetCharge_nbins(80), jetCharge_max(9.0),
jetChargeKappa(0.5),
z_nbins(50),
jt_nbins(50), jt_max(5.0),
theta_nbins(50), theta_max(1.0),
r_nbins(20), r_max(1.0),
_jetCount(0.0),
h_nJets(nullptr), h_sumPt(nullptr), h_nCones(nullptr),
h_pt(nullptr), h_eta(nullptr), h_phi(nullptr), h_etaPhi(nullptr), h_mass(nullptr),
h_mult(nullptr), h_multPos(nullptr), h_multNeg(nullptr), h_mult0(nullptr),
h_netQ(nullptr), h_jetCharge(nullptr),
_profiles(kAxes*kMoments,nullptr), _ueProfiles(kAxes*kMatched,nullptr), _derived(kRegions*kAxes*kDerived,nullptr),
h_z(3,nullptr), h_jt(3,nullptr), h_theta(3,nullptr), h_r(3,nullptr), h_rho(3,nullptr)
{
  appendClassName("JetHistos");
  setName("JetHistos");
  setTitle("JetHistos");
  setHistogramBaseName("Jet");
}

JetHistos::JetHistos(const JetHistos & source)
:
HistogramFolder(source)
{
  *this = source;
}

JetHistos & JetHistos::operator=(const JetHistos & rhs)
{
  if (this!=&rhs)
    {
    HistogramFolder::operator=(rhs);
    nJets_nbins = rhs.nJets_nbins;  nJets_max = rhs.nJets_max;
    sumPt_nbins = rhs.sumPt_nbins;  sumPt_max = rhs.sumPt_max;
    nCones_nbins = rhs.nCones_nbins;  nCones_max = rhs.nCones_max;
    pt_nbins = rhs.pt_nbins;  pt_min = rhs.pt_min;  pt_max = rhs.pt_max;
    eta_nbins = rhs.eta_nbins;  eta_min = rhs.eta_min;  eta_max = rhs.eta_max;
    phi_nbins = rhs.phi_nbins;
    mass_nbins = rhs.mass_nbins;  mass_max = rhs.mass_max;
    mult_nbins = rhs.mult_nbins;  mult_max = rhs.mult_max;
    netQ_nbins = rhs.netQ_nbins;  netQ_max = rhs.netQ_max;
    jetCharge_nbins = rhs.jetCharge_nbins;  jetCharge_max = rhs.jetCharge_max;  jetChargeKappa = rhs.jetChargeKappa;
    z_nbins = rhs.z_nbins;
    jt_nbins = rhs.jt_nbins;  jt_max = rhs.jt_max;
    theta_nbins = rhs.theta_nbins;  theta_max = rhs.theta_max;
    r_nbins = rhs.r_nbins;  r_max = rhs.r_max;
    _jetCount = rhs._jetCount;
    cloneB(rhs);
    }
  return *this;
}

void JetHistos::cloneB(const JetHistos & source)
{
  h_nJets = histogramLike(source.h_nJets);   h_sumPt = histogramLike(source.h_sumPt);
  h_nCones = histogramLike(source.h_nCones);
  h_pt = histogramLike(source.h_pt);         h_eta = histogramLike(source.h_eta);
  h_phi = histogramLike(source.h_phi);       h_etaPhi = histogramLike(source.h_etaPhi);
  h_mass = histogramLike(source.h_mass);     h_mult = histogramLike(source.h_mult);
  h_multPos = histogramLike(source.h_multPos);  h_multNeg = histogramLike(source.h_multNeg);
  h_mult0 = histogramLike(source.h_mult0);   h_netQ = histogramLike(source.h_netQ);
  h_jetCharge = histogramLike(source.h_jetCharge);
  _profiles.assign(kAxes*kMoments,nullptr);
  _ueProfiles.assign(kAxes*kMatched,nullptr);
  _derived.assign(kRegions*kAxes*kDerived,nullptr);
  for (unsigned int k=0; k<source._profiles.size() && k<_profiles.size(); k++) _profiles[k] = histogramLike(source._profiles[k]);
  for (unsigned int k=0; k<source._ueProfiles.size() && k<_ueProfiles.size(); k++)
    _ueProfiles[k] = histogramLike(source._ueProfiles[k]);
  for (unsigned int k=0; k<source._derived.size() && k<_derived.size(); k++) _derived[k] = histogramLike(source._derived[k]);
  h_z.resize(3); h_jt.resize(3); h_theta.resize(3); h_r.resize(3); h_rho.resize(3);
  for (unsigned int k=0; k<3; k++)
    {
    h_z[k] = histogramLike(source.h_z[k]);      h_jt[k] = histogramLike(source.h_jt[k]);
    h_theta[k] = histogramLike(source.h_theta[k]);  h_r[k] = histogramLike(source.h_r[k]);
    h_rho[k] = histogramLike(source.h_rho[k]);
    }
}

void JetHistos::addDefaultConfiguration(Configuration & configuration, const String & taskName)
{
  auto add = [&](const char * name, auto value) { configuration.addProperty(createKey(taskName,"HISTOGRAM",name),value); };
  add("nJets_nbins",20);      add("nJets_max",20.0);
  add("sumPt_nbins",100);     add("sumPt_max",200.0);
  add("nCones_nbins",5);      add("nCones_max",5.0);
  add("pt_nbins",100);        add("pt_min",0.0);       add("pt_max",100.0);
  add("eta_nbins",20);        add("eta_min",-1.0);     add("eta_max",1.0);
  add("phi_nbins",36);
  add("mass_nbins",50);       add("mass_max",50.0);
  add("mult_nbins",50);       add("mult_max",50.0);
  add("netQ_nbins",40);       add("netQ_max",20.0);
  add("jetCharge_nbins",40);  add("jetCharge_max",2.0);  add("jetChargeKappa",0.5);
  add("z_nbins",50);
  add("jt_nbins",50);         add("jt_max",5.0);
  add("theta_nbins",50);      add("theta_max",1.0);
  add("r_nbins",20);          add("r_max",1.0);
}

void JetHistos::configure(const String & taskName, const String & objectType, const Configuration & configuration,
                          unsigned int index __attribute__((unused)))
{
  String type = objectType.beginsWith("HISTOGRAM") ? String("HISTOGRAM") : objectType;
  auto i = [&](const char * name) { return configuration.valueInt(createKey(taskName,type,name)); };
  auto d = [&](const char * name) { return configuration.valueDouble(createKey(taskName,type,name)); };
  nJets_nbins = i("nJets_nbins");  nJets_max = d("nJets_max");
  sumPt_nbins = i("sumPt_nbins");  sumPt_max = d("sumPt_max");
  nCones_nbins = i("nCones_nbins");  nCones_max = d("nCones_max");
  pt_nbins = i("pt_nbins");  pt_min = d("pt_min");  pt_max = d("pt_max");
  eta_nbins = i("eta_nbins");  eta_min = d("eta_min");  eta_max = d("eta_max");
  phi_nbins = i("phi_nbins");
  mass_nbins = i("mass_nbins");  mass_max = d("mass_max");
  mult_nbins = i("mult_nbins");  mult_max = d("mult_max");
  netQ_nbins = i("netQ_nbins");  netQ_max = d("netQ_max");
  jetCharge_nbins = i("jetCharge_nbins");  jetCharge_max = d("jetCharge_max");  jetChargeKappa = d("jetChargeKappa");
  z_nbins = i("z_nbins");
  jt_nbins = i("jt_nbins");  jt_max = d("jt_max");
  theta_nbins = i("theta_nbins");  theta_max = d("theta_max");
  r_nbins = i("r_nbins");  r_max = d("r_max");
}

const char * JetHistos::momentName(unsigned int m)   { return m<kMoments ? kMomentName[m] : ""; }
String JetHistos::ueMomentName(unsigned int m) { return m<kMatched ? String("ue_")+kMomentName[m] : String(""); }
const char * JetHistos::derivedName(unsigned int d) { return d<kDerived ? kDerivedName[d] : ""; }
String JetHistos::derivedHistogramName(unsigned int region, unsigned int d, unsigned int axis) const
{
  return createName(_histogramBaseName,profileName((String(kRegionPrefix[region])+kDerivedName[d]).data(),axis));
}

String JetHistos::profileName(const char * name, unsigned int axis)
{
  return String(name)+String(kAxisSuffix[axis]);
}

void JetHistos::create()
{
  if (reportDebug(__FUNCTION__)) { printCR(); }
  const double twoPi = 2.0*M_PI;
  auto name = [this](const char * n) { return createName(_histogramBaseName,n); };
  h_nJets   = createHistogram(name("nJets"),nJets_nbins,0.0,nJets_max,"n_{jets}","Events");
  h_sumPt   = createHistogram(name("sumPt"),sumPt_nbins,0.0,sumPt_max,"#Sigma p_{T,jet} (GeV/c)","Events");
  h_nCones  = createHistogram(name("nCones"),nCones_nbins,0.0,nCones_max,"n_{cones}","Events");
  h_pt      = createHistogram(name("pt"),pt_nbins,pt_min,pt_max,"p_{T,jet} (GeV/c)","Jets");
  h_eta     = createHistogram(name("eta"),eta_nbins,eta_min,eta_max,"#eta_{jet}","Jets");
  h_phi     = createHistogram(name("phi"),phi_nbins,0.0,twoPi,"#varphi_{jet}","Jets");
  h_etaPhi  = createHistogram(name("etaPhi"),eta_nbins,eta_min,eta_max,phi_nbins,0.0,twoPi,"#eta_{jet}","#varphi_{jet}","Jets");
  h_mass    = createHistogram(name("mass"),mass_nbins,0.0,mass_max,"m_{jet} (GeV/c^{2})","Jets");
  h_mult    = createHistogram(name("mult"),mult_nbins,0.0,mult_max,"N","Jets");
  h_multPos = createHistogram(name("multPos"),mult_nbins,0.0,mult_max,"N_{+}","Jets");
  h_multNeg = createHistogram(name("multNeg"),mult_nbins,0.0,mult_max,"N_{-}","Jets");
  h_mult0   = createHistogram(name("mult0"),mult_nbins,0.0,mult_max,"N_{0}","Jets");
  h_netQ    = createHistogram(name("netQ"),netQ_nbins,-netQ_max,netQ_max,"Q","Jets");
  h_jetCharge = createHistogram(name("jetCharge"),jetCharge_nbins,-jetCharge_max,jetCharge_max,"Q_{#kappa}","Jets");
  for (unsigned int a=0; a<kAxes; a++)
    {
    const bool vsPt = a==kVsPt;
    const int nBins = vsPt ? pt_nbins : mult_nbins;
    const double low = vsPt ? pt_min : 0.0, high = vsPt ? pt_max : mult_max;
    const char * axisTitle = vsPt ? "p_{T,jet} (GeV/c)" : "N";
    for (unsigned int m=0; m<kMoments; m++)
      _profiles[a*kMoments+m] = createProfile(name(profileName(kMomentName[m],a).data()),nBins,low,high,axisTitle,kMomentTitle[m]);
    for (unsigned int m=0; m<kMatched; m++)
      _ueProfiles[a*kMatched+m] = createProfile(name(profileName(ueMomentName(m).data(),a).data()),nBins,low,high,axisTitle,
                                                String(kMomentTitle[m])+"_{UE}");
    }
  for (unsigned int k=0; k<3; k++)
    {
    String c = kClass[k], t = kClassTitle[k];
    h_z[k]     = createHistogram(createName(_histogramBaseName,c+"_z"),z_nbins,0.0,1.0+1.0E-9,"z","N"+t);
    h_jt[k]    = createHistogram(createName(_histogramBaseName,c+"_jt"),jt_nbins,0.0,jt_max,"j_{T} (GeV/c)","N"+t);
    h_theta[k] = createHistogram(createName(_histogramBaseName,c+"_theta"),theta_nbins,0.0,theta_max,"#theta","N"+t);
    h_r[k]     = createHistogram(createName(_histogramBaseName,c+"_r"),r_nbins,0.0,r_max,"r","N"+t);
    h_rho[k]   = createHistogram(createName(_histogramBaseName,c+"_rho"),r_nbins,0.0,r_max,"r","#Sigma p_{T}/p_{T,jet}"+t);
    }
}

void JetHistos::loadFrom(const Folder & inputFile)
{
  if (reportDebug(__FUNCTION__)) { printCR(); }
  auto h = [&](const char * n) { return importHistogram(inputFile,createName(_histogramBaseName,n)); };
  auto p = [&](const String & n) { return importProfile(inputFile,createName(_histogramBaseName,n)); };
  h_nJets = h("nJets");  h_sumPt = h("sumPt");  h_nCones = h("nCones");
  h_pt = h("pt");  h_eta = h("eta");  h_phi = h("phi");  h_etaPhi = h("etaPhi");  h_mass = h("mass");
  h_mult = h("mult");  h_multPos = h("multPos");  h_multNeg = h("multNeg");  h_mult0 = h("mult0");
  h_netQ = h("netQ");  h_jetCharge = h("jetCharge");
  _profiles.assign(kAxes*kMoments,nullptr);
  _ueProfiles.assign(kAxes*kMatched,nullptr);
  _derived.assign(kRegions*kAxes*kDerived,nullptr);
  for (unsigned int a=0; a<kAxes; a++)
    {
    for (unsigned int m=0; m<kMoments; m++) _profiles[a*kMoments+m] = p(profileName(kMomentName[m],a));
    for (unsigned int m=0; m<kMatched; m++) _ueProfiles[a*kMatched+m] = p(profileName(ueMomentName(m).data(),a));
    }
  for (unsigned int k=0; k<3; k++)
    {
    String c = kClass[k];
    h_z[k]     = importHistogram(inputFile,createName(_histogramBaseName,c+"_z"));
    h_jt[k]    = importHistogram(inputFile,createName(_histogramBaseName,c+"_jt"));
    h_theta[k] = importHistogram(inputFile,createName(_histogramBaseName,c+"_theta"));
    h_r[k]     = importHistogram(inputFile,createName(_histogramBaseName,c+"_r"));
    h_rho[k]   = importHistogram(inputFile,createName(_histogramBaseName,c+"_rho"));
    }
  importAllOrNone(inputFile,derivedHistograms());   // the derived histograms, if the folder has them (all)
}

void JetHistos::fillConstituent(unsigned int k, double z, double jt, double theta, double r)
{
  h_z[k]->fill(z);
  h_jt[k]->fill(jt);
  h_theta[k]->fill(theta);
  h_r[k]->fill(r);
  h_rho[k]->fill(r,z);
}

void JetHistos::fill(const std::vector<const Jet*> & jets, const std::vector<Multiplicities> & cones)
{
  double sumPt = 0.0;
  for (const Jet * jet : jets) sumPt += jet->pt();
  h_nJets->fill(double(jets.size()));
  h_sumPt->fill(sumPt);
  h_nCones->fill(double(cones.size()));
  _jetCount += double(jets.size());
  for (const Jet * jet : jets)
    {
    const double pt = jet->pt(), eta = jet->eta(), phi = jet->phi(), mass = jet->mass();
    double nPos = 0, nNeg = 0, n0 = 0, jetCharge = 0;
    for (const Particle * particle : jet->constituents)
      {
      const MATH::VectorLorentz & p = particle->momentum();
      double q = particle->type().charge();
      double z = momentumFraction(p,jet->momentum);
      double jt = transverseToJet(p,jet->momentum);
      double theta = angleToJet(p,jet->momentum);
      double r = deltaR(p,jet->momentum);
      fillConstituent(0,z,jt,theta,r);
      if (q>0)      { nPos += 1.0; fillConstituent(1,z,jt,theta,r); }
      else if (q<0) { nNeg += 1.0; fillConstituent(2,z,jt,theta,r); }
      else            n0 += 1.0;
      if (q!=0.0 && z>0.0) jetCharge += q*std::pow(z,jetChargeKappa);
      }
    const double n = jet->multiplicity();
    const double netQ = nPos - nNeg;   // net charge: a count (the jet charge alone is weighted by the momenta)
    h_pt->fill(pt);
    h_eta->fill(eta);
    h_phi->fill(phi);
    h_etaPhi->fill(eta,phi,1.0);
    h_mass->fill(mass);
    h_mult->fill(n);
    h_multPos->fill(nPos);
    h_multNeg->fill(nNeg);
    h_mult0->fill(n0);
    h_netQ->fill(netQ);
    h_jetCharge->fill(jetCharge);
    double v[kMoments];
    matchedValues(nPos,nNeg,n0,v);
    v[kJetCharge] = jetCharge;  v[kJetCharge2] = jetCharge*jetCharge;  v[kMass] = mass;
    const double x[kAxes] = {pt, n};
    for (unsigned int a=0; a<kAxes; a++)
      {
      for (unsigned int m=0; m<kMoments; m++) _profiles[a*kMoments+m]->fill(x[a],v[m]);
      for (const Multiplicities & cone : cones)
        {
        double b[kMatched];
        matchedValues(cone.nPos,cone.nNeg,cone.n0,b);
        for (unsigned int m=0; m<kMatched; m++) _ueProfiles[a*kMatched+m]->fill(x[a],b[m]);
        }
      }
    }
}
void JetHistos::scaleObject(double factor)
{
  for (Histogram * h : {h_nJets, h_sumPt, h_nCones}) if (h) h->scale(factor);
}

void JetHistos::normalize(double eventFactor)
{
  scaleObject(eventFactor);
  if (!(_jetCount>0.0)) return;
  const double perJet = 1.0/_jetCount;
  std::vector<Histogram*> jetHistograms = {h_pt, h_eta, h_phi, h_etaPhi, h_mass, h_mult, h_multPos, h_multNeg, h_mult0,
                                           h_netQ, h_jetCharge};
  for (unsigned int k=0; k<3; k++)
    for (Histogram * h : {h_z[k], h_jt[k], h_theta[k], h_r[k], h_rho[k]}) jetHistograms.push_back(h);
  for (Histogram * h : jetHistograms) if (h) h->scale(perJet);
}

void JetHistos::createDerived()
{
  if (reportDebug(__FUNCTION__)) { printCR(); }
  _derived.assign(kRegions*kAxes*kDerived,nullptr);
  for (unsigned int r=0; r<kRegions; r++)
    for (unsigned int a=0; a<kAxes; a++)
      {
      const bool vsPt = a==kVsPt;
      const int nBins = vsPt ? pt_nbins : mult_nbins;
      const double low = vsPt ? pt_min : 0.0, high = vsPt ? pt_max : mult_max;
      const char * axisTitle = vsPt ? "p_{T,jet} (GeV/c)" : "N";
      for (unsigned int d=(r==kCorrected ? kDF2 : 0); d<kDerived; d++)
        _derived[(r*kAxes+a)*kDerived+d] = createHistogram(derivedHistogramName(r,d,a),nBins,low,high,axisTitle,
                                                           String(kDerivedTitle[d])+kRegionTitle[r],2);
      }
}

HistogramFolder::HistogramList JetHistos::derivedHistograms()
{
  HistogramList list;
  for (unsigned int r=0; r<kRegions; r++)
    for (unsigned int a=0; a<kAxes; a++)
      for (unsigned int d=(r==kCorrected ? kDF2 : 0); d<kDerived; d++)
        list.push_back({&_derived[(r*kAxes+a)*kDerived+d], derivedHistogramName(r,d,a)});
  return list;
}

void JetHistos::calculateDerived()
{
  if (!hasDerived()) throw Exception("The derived histograms were not created (createDerived())",__FUNCTION__);
  for (Histogram * h : _derived) if (h) h->reset();
  auto set = [](Histogram * h, unsigned int k, double value) { if (h && std::isfinite(value)) h->setBinAtGlobal(k,1,value,0.0); };
  auto ratio = [](double numerator, double denominator)
    { return denominator!=0.0 ? numerator/denominator : std::numeric_limits<double>::quiet_NaN(); };
  // the means, factorial cumulants and normalized cumulants of one region (jets or cones) in bin k of axis a
  struct Cumulants { double f1[4]; double F2[kDerived]; double var[5]; bool ok; };
  auto cumulants = [&](const std::vector<Profile*> & profiles, unsigned int stride, unsigned int a, unsigned int k)
    {
    Cumulants c;
    const Profile * first = profiles[a*stride+kMult];
    c.ok = first && first->nEntries(k)>0;
    if (!c.ok) return c;
    auto m = [&](unsigned int q) { return profiles[a*stride+q]->binValueAtGlobal(k); };
    const double f1[4] = { m(kMult), m(kMultPos), m(kMultNeg), m(kMult0) };
    const unsigned int f2[4] = { kF2, kF2Pos, kF2Neg, kF20 };
    for (unsigned int i=0; i<4; i++)
      {
      c.f1[i] = f1[i];
      c.F2[kDF2+i] = m(f2[i]) - f1[i]*f1[i];
      c.var[i] = m(f2[i]) + f1[i] - f1[i]*f1[i];
      }
    c.var[4] = m(kNetQ2) - m(kNetQ)*m(kNetQ);
    c.F2[kDF2PosNeg] = m(kPosNeg) - f1[1]*f1[2];
    c.F2[kDF2Pos0]   = m(kPos0)   - f1[1]*f1[3];
    c.F2[kDF2Neg0]   = m(kNeg0)   - f1[2]*f1[3];
    return c;
    };
  // R2 and nu_dyn from the factorial cumulants and the means of N+ and N-
  auto fillR2 = [&](unsigned int r, unsigned int a, unsigned int k, const double F2[kDerived], double fPos, double fNeg)
    {
    const double r2pp = ratio(F2[kDF2Pos],fPos*fPos), r2mm = ratio(F2[kDF2Neg],fNeg*fNeg), r2pm = ratio(F2[kDF2PosNeg],fPos*fNeg);
    set(derived(r,kR2PosPos,a),k,r2pp);
    set(derived(r,kR2NegNeg,a),k,r2mm);
    set(derived(r,kR2PosNeg,a),k,r2pm);
    set(derived(r,kNuDyn,a),k,r2pp + r2mm - 2.0*r2pm);
    };
  for (unsigned int a=0; a<kAxes; a++)
    {
    const unsigned int nBins = _profiles[a*kMoments+kMult]->nBinsTotal();
    for (unsigned int k=0; k<nBins; k++)
      {
      const Cumulants jet = cumulants(_profiles,kMoments,a,k), ue = cumulants(_ueProfiles,kMatched,a,k);
      const Cumulants * regions[2] = { &jet, &ue };
      for (unsigned int r=kJet; r<=kUe; r++)
        {
        const Cumulants & c = *regions[r];
        if (!c.ok) continue;
        for (unsigned int i=0; i<5; i++) set(derived(r,kVar+i,a),k,c.var[i]);
        for (unsigned int d=kDF2; d<=kDF2Neg0; d++) set(derived(r,d,a),k,c.F2[d]);
        fillR2(r,a,k,c.F2,c.f1[1],c.f1[2]);
        }
      if (!(jet.ok && ue.ok)) continue;
      // jets corrected for the underlying event: the factorial cumulants and the means of independent sources add
      double F2[kDerived];
      for (unsigned int d=kDF2; d<=kDF2Neg0; d++) { F2[d] = jet.F2[d] - ue.F2[d]; set(derived(kCorrected,d,a),k,F2[d]); }
      fillR2(kCorrected,a,k,F2,jet.f1[1]-ue.f1[1],jet.f1[2]-ue.f1[2]);
      }
    }
}

} // namespace Datum
