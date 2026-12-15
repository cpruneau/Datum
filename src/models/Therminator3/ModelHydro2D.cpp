#include "ModelHydro2D.hpp"
#include "XmlDocument.hpp"
#include "XmlScalarField.hpp"
#include "XmlVectorField.hpp"
#include "FileSystem.hpp"
#include "NameHelpers.hpp"

using Datum::MATH::twoPiCube;
using Datum::MATH::twoPi;
using Datum::Physics::hBarC;

namespace Datum
{
  ModelHydro2D::ModelHydro2D()
  :
  Model()
  {    }

  void ModelHydro2D::configure(const String & taskName,
                         const String & typeName,
                         const Configuration & configuration)
  {
  Model::configure(taskName,typeName,configuration);
  String path = FileSystem::configuredPath(configuration.valueString(createKey(taskName,typeName,"HYPERS:IMPORT:PATH")),
                                           "DATUM_HYPERSURFACE_PATH");
  String fileName = configuration.valueString(createKey(taskName,typeName,"HYPERS:IMPORT:FILE_NAME"));
  readFromXmlFile(path.c_str(),fileName.c_str());
  }

  double ModelHydro2D::calculateIntegrand(ThermalHadron & hadron)
  {
  // Type of _statistics Bose-Einstein or Fermi-Dirac
  ParticleType & type = hadron.type();
  double sf    = type.spinFactor();
  double stat  = type.statistics();
  double mass  = type.mass();
  double mass2 = mass*mass;
  double chemPotential = chemicalPotential(type);

  double zeta      = _distanceField.randomX(Datum::MATH::randomGenerator().random());
  double sPhi      = _distanceField.randomY(Datum::MATH::randomGenerator().random());
  double sRapidity = _sRapidityRange * (Datum::MATH::randomGenerator().random() - 0.5); // * _sRapidityRange;
  double dhs       = _distanceField.interpolate(zeta,sPhi,0.0);
  const double point[3] = { zeta, sPhi, 0.0 };
  double dD[2], fluid[2];
  _distanceDerivatives.evaluateInto(point,dD);        // dD/dzeta, dD/dphi
  _fluidVelocity.evaluateInto(point,fluid);           // vT, phi
  double dDdZeta   = dD[0];
  double dDdPhi    = dD[1];
  double vT        = fluid[0];
  double gammaT    = gammaAtBeta(vT);
  double phiF      = fluid[1];
  double tau       = _tauI + dhs*std::sin(zeta);
  double rho       = dhs*std::cos(zeta);
  _position.setTXYZ(tau*std::cosh(sRapidity),rho*std::cos(sPhi),rho*std::sin(sPhi),tau*std::sinh(sRapidity));

  // pT = u/(1-u): its own random number, zeta must stay the hypersurface angle used by dSigmaP below
  double u         = Datum::MATH::randomGenerator().random();
  double zetac     = (u>0.9999999) ? 0.00000001 : 1.00-u;
  double pT        = u/zetac;
  double dPt       = 1.0/(zetac*zetac);
  double pPhi      = twoPi() * Datum::MATH::randomGenerator().random();
  double pRapidity = _pRapidityRange * (Datum::MATH::randomGenerator().random() - 0.5);
  double mT        = std::sqrt(mass2+pT*pT);
  double e         = mT * std::cosh(pRapidity);
  _momentum.setTXYZ(e,pT*std::cos(pPhi),pT*std::sin(pPhi),mT*std::sinh(pRapidity));

  double pDotU   = gammaT * (mT*std::cosh(pRapidity-sRapidity) - vT*pT*std::cos(sPhi-pPhi+phiF));
  double dSigmaP =  dhs*(_tauI+dhs*std::sin(zeta))
  * (
     dhs*std::cos(zeta)*(mT*std::sin(zeta)*std::cosh(pRapidity-sRapidity)+pT*std::cos(zeta)*std::cos(sPhi-pPhi))
     + dDdZeta*std::cos(zeta)*(-mT*std::cos(zeta)*std::cosh(pRapidity-sRapidity) + pT*std::sin(zeta)*std::cos(sPhi-pPhi))
     + dDdPhi*pT*std::sin(sPhi-pPhi)
     );
  if (_backFlow)
    {
    // only particle emission directed back to the hydro-region
    if(dSigmaP >= 0.0)
      dSigmaP = 0.0;
    else
      dSigmaP = -dSigmaP;
    }
  else
    {
    // disable particle emission back to the hydro-region
    if(dSigmaP < 0.0) dSigmaP = 0.0;
    }
  double denom = stat + std::exp( (pDotU-chemPotential)/_temperature.value() );
  double integrand = sf*pT*dPt*dSigmaP/(denom*twoPiCube());
  return integrand;
  }

  void ModelHydro2D::setHypercubeVolume()
  {
  // zeta x phi ranges of the hypersurface grid x spatial rapidity (Therminator 2 Hypersurface_Lhyquid2D)
  _sVolume = (_distanceField.maximum(0)-_distanceField.minimum(0)) * (_distanceField.maximum(1)-_distanceField.minimum(1)) * _sRapidityRange;
  _pVolume = _pRapidityRange * 1.0 * twoPi();
  }

  void   ModelHydro2D::readFromXmlFile(const char * inputPath,
                                        const char * inputFileName)
  {
  double temperature, muB, muI, muS, muC;
  String systemName;
  String deviceName;
  double systemEnergy;
  double centralityMin;
  double centralityMax;
  double impactParameter;
  //double _centerT;
  printCR();
  printValue("Reading from xml file named",inputFileName);
  printValue("from path named",inputPath);
  XmlDocument xmlDoc = XmlDocument::read(inputPath,inputFileName);
  const XmlElement & root = xmlDoc.root();
  // text of the PARAMETER element with the given name attribute
  auto parameter = [&root](const char * name) -> String
    {
    const XmlElement * e = root.findFirst("PARAMETER","name",name);
    if (!e) throw XmlException(String("No PARAMETER named ")+name,"readFromXmlFile()");
    return e->text();
    };
  // files name this parameter Tau_i (as for ModelHydro3D); "_tau _i" is the name used by the previous reader
  _tauI            = (root.findFirst("PARAMETER","name","Tau_i") ? parameter("Tau_i") : parameter("_tau _i")).atof()/hBarC();       // [GeV^-1]
  temperature     = parameter("Temperature").atof() * 0.001;  // [GeV]
  muB             = parameter("Mu_B").atof() * 0.001;
  muI             = parameter("Mu_I").atof() * 0.001;
  muS             = parameter("Mu_S").atof() * 0.001;
  muC             = parameter("Mu_C").atof() * 0.001;        // [GeV]
  systemEnergy = parameter("colliding_energy").atof();    // [GeV]
  centralityMin   = parameter("centrality_min").atof();      // [%]
  centralityMax   = parameter("centrality_max").atof();     // [%]
  impactParameter = parameter("impact_parameter").atof();    // [fm]
  //_centerT = xmlDoc.getXmlContent().atof();  // [MeV]
  deviceName      = parameter("device");
  systemName = parameter("colliding_system");
  _distanceField       = XmlScalarField::read(root,"Distance");      // [GeV^-1]
  _fluidVelocity       = XmlVectorField::read(root,"FluidVelocity",{"FluidVt","FluidPhi"});   // [c], [rad]

  setTemperature(temperature);
  setMuB(muB);
  setMuI(muI);
  setMuS(muS);
  setMuC(muC);
  setSystemName(systemName);
  setSystemEnergy(systemEnergy);
  setCentralityRange(centralityMin,centralityMax);
  setImpactParameter(impactParameter);
  // _distanceField derivatives: from the file when given, otherwise by finite differences
  readDistanceDerivatives(root,2);
  }

} // namespace Datum
