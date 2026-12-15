/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file Therminator2EventReader.cpp
//! @brief Implementation of Therminator2TextFile and Therminator2EventReader.
#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <string>
#include "Therminator2EventReader.hpp"
#include "Exceptions.hpp"
#include "FileSystem.hpp"
#include "PrintHelpers.hpp"

namespace Datum
{

// ---------------------------------------------------------------- Therminator2TextFile

Therminator2TextFile::Therminator2TextFile(const String & fileName)
:
_fileName(fileName), _in(fileName.c_str()), _lineNumber(0)
{
  if (!_in.is_open()) throw FileException(fileName,"Cannot open the THERMINATOR 2 event file","Therminator2TextFile");
}

namespace
{
//! Text between a tag "#<TAG>" and the end of the line (the closing tag removed). @return true if the line has the tag
bool tagged(const std::string & line, const char * tag, std::string & value)
{
  std::string open = std::string("#<") + tag + ">";
  if (line.compare(0, open.size(), open) != 0) return false;
  value = line.substr(open.size());
  std::string::size_type close = value.find("</");
  if (close != std::string::npos) value.erase(close);
  return true;
}
}

bool Therminator2TextFile::nextEvent(std::vector<Therminator2Particle> & particles, unsigned long long & eventId)
{
  particles.clear();
  std::string line, value;
  bool haveId = false;
  while (std::getline(_in, line))
    {
    _lineNumber++;
    if (tagged(line, "EVENT_ID", value))
      {
      eventId = std::strtoull(value.c_str(), nullptr, 0);      // written in hexadecimal, 0x...
      haveId = true;
      continue;
      }
    if (tagged(line, "NO_OF_PARTICLES", value))
      {
      char * end = nullptr;
      long n = std::strtol(value.c_str(), &end, 10);
      if (end == value.c_str() || n < 0)
        throw FileException(_fileName, String("Invalid number of particles, line ") + String(std::to_string(_lineNumber).c_str()), "Therminator2TextFile::nextEvent");
      if (!haveId) eventId = 0;
      particles.reserve(n);
      while (long(particles.size()) < n)
        {
        if (!std::getline(_in, line))
          throw FileException(_fileName, "Incomplete THERMINATOR 2 event (fewer particles than announced)", "Therminator2TextFile::nextEvent");
        _lineNumber++;
        if (line.empty() || line[0] == '#') continue;
        std::istringstream fields(line);
        Therminator2Particle p;
        int decayed = 0;
        if (!(fields >> p.eid >> p.fatherEid >> p.pdg >> p.fatherPdg >> p.rootPdg >> decayed >> p.mass
                     >> p.e >> p.px >> p.py >> p.pz >> p.t >> p.x >> p.y >> p.z))
          throw FileException(_fileName, String("Malformed particle, line ") + String(std::to_string(_lineNumber).c_str()), "Therminator2TextFile::nextEvent");
        p.decayed = decayed != 0;
        particles.push_back(p);
        }
      return true;
      }
    if (line.empty() || line[0] == '#') continue;              // header and other comments
    throw FileException(_fileName, String("Particle outside an event, line ") + String(std::to_string(_lineNumber).c_str()), "Therminator2TextFile::nextEvent");
    }
  return false;
}

// ---------------------------------------------------------------- Therminator2EventReader

Therminator2EventReader::Therminator2EventReader()
:
EventProcessor(),
_inputFileNames(), _nextFileIndex(0), _inputFile(), _selection(kFinal), _eventId(0), _particles(), _typeOfCode(), _skippedCodes()
{
  appendClassName("Therminator2EventReader");
  setMinimumReportLevel(Object::kInfo);
  setName("Therminator2EventReader");
  setTitle("Therminator2EventReader");
}

Therminator2EventReader::Therminator2EventReader(const Therminator2EventReader & source)
:
EventProcessor(source),
_inputFileNames(source._inputFileNames), _nextFileIndex(0), _inputFile(), _selection(source._selection), _eventId(0),
_particles(), _typeOfCode(), _skippedCodes()
{ }

Therminator2EventReader & Therminator2EventReader::operator=(const Therminator2EventReader & source)
{
  if (this != &source)
    {
    EventProcessor::operator=(source);
    _inputFileNames = source._inputFileNames;
    _nextFileIndex  = 0;
    _inputFile.reset();
    _selection      = source._selection;
    _eventId        = 0;
    _particles.clear();
    _typeOfCode.clear();
    _skippedCodes.clear();
    }
  return *this;
}

void Therminator2EventReader::setDefaultConfiguration()
{
  EventProcessor::setDefaultConfiguration();
  String taskName = name();
  const char * importPath = FileSystem::environment("DATUM_DATA_IMPORT_PATH");
  _configuration.addProperty(createKey(taskName,"DataImportPath"),  String(importPath ? importPath : ""));
  _configuration.addProperty(createKey(taskName,"DataImportFile"),  String("event*.txt"));
  _configuration.addProperty(createKey(taskName,"DataImportDepth"), 2);
  _configuration.addProperty(createKey(taskName,"PARTICLES"),       String("final"));
}

bool Therminator2EventReader::selectionOf(const String & name, Selection & selection)
{
  if (name == String("final"))      { selection = kFinal;      return true; }
  if (name == String("primordial")) { selection = kPrimordial; return true; }
  if (name == String("all"))        { selection = kAll;        return true; }
  return false;
}

bool Therminator2EventReader::selected(const Therminator2Particle & particle, Selection selection)
{
  switch (selection)
    {
    case kFinal:      return !particle.decayed;
    case kPrimordial: return particle.isPrimordial();
    case kAll:        return true;
    }
  return false;
}

void Therminator2EventReader::initialize()
{
  if (reportStart(__FUNCTION__)) { printCR(); }
  EventProcessor::initialize();
  const String taskName = name();
  String path    = FileSystem::expand(_configuration.valueString(createKey(taskName,"DataImportPath")));
  String pattern = _configuration.valueString(createKey(taskName,"DataImportFile"),true,"event*.txt");
  int    depth   = _configuration.valueInt(createKey(taskName,"DataImportDepth"),true,2);
  String particles = _configuration.valueString(createKey(taskName,"PARTICLES"),true,"final");
  if (!selectionOf(particles,_selection))
    throw ConfigurationException(createKey(taskName,"PARTICLES"),String("must be final, primordial or all, not ")+particles,__FUNCTION__);
  if (path.isNull())
    throw ConfigurationException(createKey(taskName,"DataImportPath"),"File or directory of the THERMINATOR 2 events not set",__FUNCTION__);
  _inputFileNames.clear();
  if (FileSystem::isFile(path))
    _inputFileNames.push_back(path);
  else if (FileSystem::isDirectory(path))
    {
    FileSystem::ListOptions options;
    options.depth       = depth;
    options.directories = false;
    options.order       = FileSystem::ListOptions::kName;
    if (!pattern.isNull()) options.include.push_back(pattern);
    for (const FileSystem::EntryInfo & entry : FileSystem::list(path,options))
      if (entry.isFile()) _inputFileNames.push_back(entry.path);
    std::sort(_inputFileNames.begin(),_inputFileNames.end(),
              [](const String & a, const String & b) { return a.str() < b.str(); });
    }
  else
    throw ConfigurationException(createKey(taskName,"DataImportPath"),String("no file or directory ")+path,__FUNCTION__);
  if (_inputFileNames.empty())
    throw ConfigurationException(createKey(taskName,"DataImportFile"),String("no THERMINATOR 2 event file ")+pattern+" in "+path,__FUNCTION__);
  _nextFileIndex = 0;
  _inputFile.reset();
  _typeOfCode.clear();
  _skippedCodes.clear();
  if (reportInfo(__FUNCTION__))
    {
    printValue("THERMINATOR2:Particles",particles);
    printValue("THERMINATOR2:Files",long(_inputFileNames.size()));
    for (const String & file : _inputFileNames) printValue("THERMINATOR2:File",file);
    }
}

bool Therminator2EventReader::openNextFile()
{
  _inputFile.reset();
  if (_nextFileIndex >= _inputFileNames.size()) return false;
  _inputFile.reset(new Therminator2TextFile(_inputFileNames[_nextFileIndex++]));
  if (reportDebug(__FUNCTION__)) printValue("THERMINATOR2:Reading",_inputFile->fileName());
  return true;
}

ParticleType * Therminator2EventReader::particleType(int pdg)
{
  auto found = _typeOfCode.find(pdg);
  if (found != _typeOfCode.end())
    {
    if (!found->second) _skippedCodes[pdg]++;
    return found->second;
    }
  ParticleDb & particleDb = db();
  ParticleType * type = (particleDb.findIndexForPdgCode(pdg) >= 0) ? particleDb.findPdgCode(pdg) : nullptr;
  _typeOfCode[pdg] = type;
  if (!type) _skippedCodes[pdg]++;
  return type;
}

void Therminator2EventReader::execute()
{
  // the next event, in the current or a following file
  while (true)
    {
    if (!_inputFile && !openNextFile())
      throw EndOfDataException(_inputFileNames.empty() ? String() : _inputFileNames.back(),"End of the THERMINATOR 2 input",__FUNCTION__);
    if (_inputFile->nextEvent(_particles,_eventId)) break;
    _inputFile.reset();                                      // end of this file: go to the next one
    }
  Event & theEvent = event();
  ParticleFilter * particleFilter = particleFilters().empty() ? nullptr : particleFilters()[0];
  for (const Therminator2Particle & p : _particles)
    {
    if (!selected(p,_selection)) continue;
    ParticleType * type = particleType(p.pdg);
    if (!type) continue;                                     // not in the particle database (reported by finalize())
    Particle & particle = Particle::factory().nextObject();
    particle.reset();
    particle.setType(type);
    particle.setLive(_selection == kPrimordial || !p.decayed);
    particle.setEPxPyPz(p.e,p.px,p.py,p.pz);
    particle.setXYZT(p.x,p.y,p.z,p.t);
    if (!particleFilter || particleFilter->accept(particle)) theEvent.addParticle(&particle);
    }
  _eventAccepted.increment();
  _taskExecuted.increment();
}

void Therminator2EventReader::finalize()
{
  if (!_skippedCodes.empty() && reportWarning(__FUNCTION__))
    {
    printValue("Particles skipped: PDG codes not in the particle database",long(_skippedCodes.size()));
    for (auto & entry : _skippedCodes)
      {
      String label = "PDG code "; label += entry.first;
      printValue(label.data(),entry.second);
      }
    }
  _inputFile.reset();
  EventProcessor::finalize();
}

} // namespace Datum
