/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file TestTherminator2Reader.cpp
//! @brief Test program of the reader of THERMINATOR 2 text events (run by ctest).
//
// Writes events as THERMINATOR 2.0.3 does (EventGenerator::SaveAsText() and Particle::MakeTEXTEntry(), same stream
// flags), reads them back with Therminator2TextFile, and checks the fields, the selections of Therminator2EventReader
// (final, primordial, all) and the errors on malformed files. Prints each failed check and exits with the number of
// failures (0: all passed).
//
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "Exceptions.hpp"
#include "Therminator2EventReader.hpp"

using namespace Datum;

namespace
{
int nChecks = 0, nFailures = 0;

void check(bool ok, const std::string & what, int line)
{
  nChecks++;
  if (ok) return;
  nFailures++;
  std::printf("FAILED (line %d): %s\n", line, what.c_str());
}

const double kHbarC = 0.197327;

//! A line as Particle::MakeTEXTEntry() of THERMINATOR 2 writes it (positions in GeV^-1, written in fm).
std::string entry(long eid, long fathereid, int pid, int fatherpid, int rootpid, int decayed, float mass, float e,
                  float px, float py, float pz, float t, float x, float y, float z)
{
  std::ostringstream oss;
  oss.flags(std::ios::right);
  oss.precision(6);
  oss.width(6);
  oss << eid << '\t' << fathereid << '\t';
  oss << pid << '\t' << fatherpid << '\t' << rootpid << '\t';
  oss << decayed << '\t';
  oss.flags(std::ios::left | std::ios::scientific);
  oss.width(15);
  oss << mass << '\t';
  oss << e << '\t' << px << '\t' << py << '\t' << pz << '\t';
  oss << t*kHbarC << '\t' << x*kHbarC << '\t' << y*kHbarC << '\t' << z*kHbarC << '\n';
  return oss.str();
}

//! An event header as EventGenerator::SaveAsText() writes it.
void header(std::ofstream & out, unsigned long long id, int n)
{
  out << "#<EVENT_ID>\t0x" << std::hex << std::uppercase << id << std::nouppercase << std::dec << "\t</EVENT_ID>" << std::endl;
  out << "#<NO_OF_PARTICLES>\t" << n << "\t</NO_OF_PARTICLES>" << std::endl;
}
} // namespace

#define CHECK(condition) check((condition), #condition, __LINE__)

int main()
{
  const char * file = "TestTherminator2Reader_event.txt";
  {
  std::ofstream out(file);
  out << "# THERMINATOR 2 text output" << std::endl;
  out << "#<EVENT_ENTRY>\tEID\tfatherEID\tPID\tfatherPID\trootPID\tdecayed\tmass\tE\tp_x\tp_y\tp_z\tt\tx\ty\tz\t</EVENT_ENTRY>" << std::endl;
  // event 1: a rho0 decaying to pi+ pi-, and a primordial pi+ and proton
  header(out, 0x5F3A2B1CULL, 5);
  out << entry(0, -1, 113, 113, 113, 1, 0.77549f, 1.2f, 0.3f, -0.4f, 0.8f, 40.0f, 10.0f, -5.0f, 2.0f);
  out << entry(1, -1, 211, 211, 211, 0, 0.13957f, 0.6f, 0.5f, 0.1f, -0.2f, 45.0f, 12.0f, 3.0f, -1.0f);
  out << entry(2, -1, 2212, 2212, 2212, 0, 0.93827f, 1.1f, 0.2f, 0.3f, 0.4f, 50.0f, 1.0f, 2.0f, 3.0f);
  out << entry(3, 0, 211, 113, 113, 0, 0.13957f, 0.7f, 0.2f, -0.3f, 0.5f, 41.0f, 10.5f, -5.2f, 2.1f);
  out << entry(4, 0, -211, 113, 113, 0, 0.13957f, 0.5f, 0.1f, -0.1f, 0.3f, 41.0f, 10.5f, -5.2f, 2.1f);
  // event 2: one particle
  header(out, 0xABCDEFULL, 1);
  out << entry(0, -1, 321, 321, 321, 0, 0.49368f, 0.9f, 0.6f, 0.0f, 0.5f, 30.0f, 0.0f, 0.0f, 0.0f);
  }

  // ---- the events and their fields
  Therminator2TextFile in(file);
  std::vector<Therminator2Particle> particles;
  unsigned long long id = 0;
  CHECK(in.nextEvent(particles, id) && id == 0x5F3A2B1CULL && particles.size() == 5);
  const Therminator2Particle & rho = particles[0], & piPlus = particles[3];
  CHECK(rho.pdg == 113 && rho.decayed && rho.isPrimordial() && std::fabs(rho.mass - 0.77549) < 1e-6);
  CHECK(piPlus.pdg == 211 && !piPlus.decayed && !piPlus.isPrimordial() && piPlus.fatherEid == 0 && piPlus.fatherPdg == 113 && piPlus.rootPdg == 113);
  CHECK(std::fabs(piPlus.e - 0.7) < 1e-6 && std::fabs(piPlus.px - 0.2) < 1e-6 && std::fabs(piPlus.pz - 0.5) < 1e-6);
  CHECK(std::fabs(piPlus.t - 41.0*kHbarC) < 1e-5 && std::fabs(piPlus.x - 10.5*kHbarC) < 1e-5);   // fm
  CHECK(particles[4].pdg == -211);

  // the selections of the reader: final (not decayed), primordial (no parent), all
  int nFinal = 0, nPrimordial = 0, nAll = 0;
  for (const Therminator2Particle & p : particles)
    {
    nFinal      += Therminator2EventReader::selected(p, Therminator2EventReader::kFinal);
    nPrimordial += Therminator2EventReader::selected(p, Therminator2EventReader::kPrimordial);
    nAll        += Therminator2EventReader::selected(p, Therminator2EventReader::kAll);
    }
  CHECK(nFinal == 4 && nPrimordial == 3 && nAll == 5);
  Therminator2EventReader::Selection s;
  CHECK(Therminator2EventReader::selectionOf("primordial", s) && s == Therminator2EventReader::kPrimordial && !Therminator2EventReader::selectionOf("decayed", s));

  CHECK(in.nextEvent(particles, id) && id == 0xABCDEFULL && particles.size() == 1 && particles[0].pdg == 321);
  CHECK(!in.nextEvent(particles, id) && particles.empty());                 // end of the file

  // ---- malformed files
  auto fails = [](const char * text)
    {
    { std::ofstream out("TestTherminator2Reader_bad.txt"); out << text; }
    Therminator2TextFile bad("TestTherminator2Reader_bad.txt");
    std::vector<Therminator2Particle> p;
    unsigned long long eventId;
    try { while (bad.nextEvent(p, eventId)) {} } catch (const FileException &) { return true; }
    return false;
    };
  CHECK(fails("#<EVENT_ID>\t0x1\t</EVENT_ID>\n#<NO_OF_PARTICLES>\t2\t</NO_OF_PARTICLES>\n0 -1 211 211 211 0 0.14 1 0 0 0 0 0 0 0\n"));
  CHECK(fails("#<NO_OF_PARTICLES>\t1\t</NO_OF_PARTICLES>\n0 -1 211 211 211 0 0.14 1 0 0\n"));
  CHECK(fails("0 -1 211 211 211 0 0.14 1 0 0 0 0 0 0 0\n"));
  bool cannotOpen = false;
  try { Therminator2TextFile none("no/such/file.txt"); } catch (const FileException &) { cannotOpen = true; }
  CHECK(cannotOpen);
  std::remove(file);
  std::remove("TestTherminator2Reader_bad.txt");

  std::printf("TestTherminator2Reader: %d checks, %d failed\n", nChecks, nFailures);
  return nFailures;
}
