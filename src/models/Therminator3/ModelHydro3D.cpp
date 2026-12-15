#include "ModelHydro3D.hpp"
#include "XmlDocument.hpp"
#include "XmlScalarField.hpp"
#include "XmlVectorField.hpp"
#include "FileSystem.hpp"
#include "NameHelpers.hpp"


namespace Datum
{

  ModelHydro3D::ModelHydro3D()
  :
  Model()
  {   }

  void ModelHydro3D::configure(const String & taskName,
                         const String & typeName,
                         const Configuration & configuration)
  {
  Model::configure(taskName,typeName,configuration);
  String path = FileSystem::configuredPath(configuration.valueString(createKey(taskName,typeName,"HYPERS:IMPORT:PATH")),
                                           "DATUM_HYPERSURFACE_PATH");
  String fileName = configuration.valueString(createKey(taskName,typeName,"HYPERS:IMPORT:FILE_NAME"));
  readFromXmlFile(path.c_str(),fileName.c_str());
  }

  double ModelHydro3D::calculateIntegrand(ThermalHadron & hadron)
  {
  // Type of _statistics Bose-Einstein or Fermi-Dirac
  ParticleType & type = hadron.type();
  double sf    = type.spinFactor();
  double stat  = type.statistics();
  double mass  = type.mass();
  double mass2 = mass*mass;
  double chemPotential = chemicalPotential(type);
  double zeta    = _distanceField.randomX( Datum::MATH::randomGenerator().random() );
  double sPhi    = _distanceField.randomY( Datum::MATH::randomGenerator().random() );
  double theta   = _distanceField.randomZ( Datum::MATH::randomGenerator().random() );;
  double dhs     = _distanceField.interpolate(zeta,sPhi,theta);
  const double point[3] = { zeta, sPhi, theta };
  double dD[3], fluid[3];
  _distanceDerivatives.evaluateInto(point,dD);        // dD/dzeta, dD/dphi, dD/dtheta
  _fluidVelocity.evaluateInto(point,fluid);           // u_x, u_y, fluid rapidity
  double dDdZeta = dD[0];
  double dDdPhi  = dD[1];
  double dDdTheta= dD[2];
  double uxFluidVelocity       = fluid[0];
  double uyFluidVelocity       = fluid[1];
  double rapidityFluidVelocity = fluid[2];
  double tau       = _tauI + dhs*std::sin(theta)*std::sin(zeta);
  double rho       = dhs * std::sin(theta)*std::cos(zeta);
  double sRapidity = dhs * std::cos(theta)/_lambda;
  _position.setTXYZ(tau *std::cosh(sRapidity),rho*std::cos(sPhi),rho*std::sin(sPhi),tau *std::sinh(sRapidity));

  // pT = u/(1-u): its own random number, zeta must stay the hypersurface angle used by dSigmaP below
  double u         = Datum::MATH::randomGenerator().random();
  double zetac     = (u>0.9999999) ? 0.00000001 : 1.00-u;
  double pT        = u/zetac;
  double dPt       = 1.0/(zetac*zetac);
  double pPhi      = twoPi() * Datum::MATH::randomGenerator().random();
  double pRapidity = _pRapidityRange * (Datum::MATH::randomGenerator().random() - 0.5);
  double mT        = std::sqrt(mass2+pT*pT);
  double e         = mT*std::cosh(pRapidity);
  _momentum.setTXYZ(e,pT*std::cos(pPhi),pT*std::sin(pPhi),mT*std::sinh(pRapidity));

  double pDotU = std::sqrt(1.0 + uxFluidVelocity * uxFluidVelocity + uyFluidVelocity*uyFluidVelocity)*mT*std::cosh(rapidityFluidVelocity - pRapidity) - pT*(uxFluidVelocity*std::cos(pPhi) + uyFluidVelocity*std::sin(pPhi));
  double dSigmaP =  dhs*dhs*std::sin(theta) *
  ( tau  / _lambda * (
                       dDdZeta * std::cos(zeta)* (-mT * std::cos(zeta) * std::cosh(pRapidity-sRapidity) + pT*std::sin(zeta)*std::cos(sPhi-pPhi))
                       + (dhs*std::sin(theta) - dDdTheta*std::cos(theta))*std::cos(zeta)*std::sin(theta)*(mT*std::sin(zeta)*std::cosh(pRapidity-sRapidity) + pT*std::cos(zeta)*std::cos(sPhi-pPhi))
                       + dDdPhi*pT*std::sin(sPhi-pPhi)
                       )
   +   (dhs * std::cos(theta) + dDdTheta*std::sin(theta))*std::sin(theta)*mT*std::cos(zeta)*std::sinh(pRapidity-sRapidity)
   );
  if (_backFlow)
    {
    // only particle emission directed back to the hydro-region
    dSigmaP = (dSigmaP >= 0.0) ? 0.0 : -dSigmaP;
    }
  else
    {
    // disable particle emission back to the hydro-region
    if (dSigmaP < 0.0) dSigmaP = 0.0;
    }
  double denom = stat + std::exp( (pDotU-chemPotential)/_temperature.value() );
  double integrand = sf*pT*dPt*dSigmaP/(denom*twoPiCube());
  return integrand; }

  void ModelHydro3D::setHypercubeVolume()
  {
  // zeta x phi x theta ranges of the hypersurface grid (Therminator 2 Hypersurface_Lhyquid3D)
  _sVolume = (_distanceField.maximum(0)-_distanceField.minimum(0)) * (_distanceField.maximum(1)-_distanceField.minimum(1))
           * (_distanceField.maximum(2)-_distanceField.minimum(2));
  _pVolume = _pRapidityRange * 1.0 * twoPi();
  }

  void ModelHydro3D::readFromXmlFile(const char * _inputPath,
                                      const char * _inputFileName)
  {
  double temperature, muB, muI, muS, muC;
  String systemName;
  double systemEnergy;
  double centralityMin;
  double centralityMax;
  double impactParameter;
  //double _centerT;

  printCR();
  printValue("Reading from xml file named",_inputFileName);
  printValue("from path named",_inputPath);
  XmlDocument xmlDoc = XmlDocument::read(_inputPath,_inputFileName);
  const XmlElement & root = xmlDoc.root();
  // text of the PARAMETER element with the given name attribute
  auto parameter = [&root](const char * name) -> String
    {
    const XmlElement * e = root.findFirst("PARAMETER","name",name);
    if (!e) throw XmlException(String("No PARAMETER named ")+name,"readFromXmlFile()");
    return e->text();
    };
  _tauI            = parameter("Tau_i").atof() / Datum::Physics::hBarC();       // [GeV^-1]
  _lambda          = parameter("Lambda").atof() / Datum::Physics::hBarC();      // [GeV^-1]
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
  //deviceName      = xmlDoc.getXmlContent().data();
  systemName = parameter("colliding_system");
  _distanceField       = XmlScalarField::read(root,"Distance");      // [GeV^-1]
  _fluidVelocity       = XmlVectorField::read(root,"FluidVelocity",{"FluidUx","FluidUy","FluidRap"});   // [1]
  setTemperature(temperature);
  setMuB(muB);
  setMuI(muI);
  setMuS(muS);
  setMuC(muC);
  setSystemName(systemName);
  setSystemEnergy(systemEnergy);
  setCentralityRange(centralityMin,centralityMax);
  setImpactParameter(impactParameter);
  // derivatives: from the file when given, otherwise by finite differences (as Therminator 2 does)
  readDistanceDerivatives(root,3);
  }

} // namespace Datum

