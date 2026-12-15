/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau
 *
 * *********************************************************************/
//! @file Therminator2EventReader.hpp
//! @brief Reading of the events of THERMINATOR 2.0.3 from its text output (EventFileType = text in events.ini).
#ifndef DATUM__Therminator2EventReader
#define DATUM__Therminator2EventReader
#include <fstream>
#include <map>
#include <memory>
#include <vector>
#include "EventProcessor.hpp"

namespace Datum
{

//!
//! @brief One particle of a THERMINATOR 2 event, as written in its text output.
//!
struct Therminator2Particle
{
  long   eid = 0;            //!< index of the particle in its event
  long   fatherEid = -1;     //!< index of its parent (-1: primordial, emitted at freeze-out)
  int    pdg = 0;            //!< PDG code
  int    fatherPdg = 0;      //!< PDG code of its parent (its own for a primordial particle)
  int    rootPdg = 0;        //!< PDG code of the primordial particle it descends from
  bool   decayed = false;    //!< whether it decayed (then its daughters follow in the event)
  double mass = 0.0;         //!< mass (GeV)
  double e = 0.0, px = 0.0, py = 0.0, pz = 0.0;   //!< energy and momentum (GeV)
  double t = 0.0, x = 0.0, y = 0.0, z = 0.0;      //!< time and position of emission (fm)
  //! @brief Whether the particle was emitted at freeze-out (it has no parent). @return true if primordial
  bool isPrimordial() const { return fatherEid < 0; }
};

//!
//! @brief Parser of the text output of THERMINATOR 2.0.3 (files events/event*.txt when EventFileType = text). A file
//! holds events one after the other: comment lines (#), among them, for each event,
//! @code
//!   #<EVENT_ID>         0x5F3A...   </EVENT_ID>
//!   #<NO_OF_PARTICLES>  1650        </NO_OF_PARTICLES>
//! @endcode
//! then one line per particle, with all the particles of the event, those that decayed included:
//! @code
//!   eid fatherEid pdg fatherPdg rootPdg decayed mass e px py pz t x y z
//! @endcode
//! (GeV, and fm for t, x, y, z; fatherEid is -1 for a primordial particle).
//!
class Therminator2TextFile
{
public:
  //! @brief Open a file. @param fileName name @throws FileException if it cannot be opened
  explicit Therminator2TextFile(const String & fileName);
  //!
  //! @brief Read the next event. @param particles its particles (replaced) @param eventId its identifier (written)
  //! @return false at the end of the file @throws FileException if an event is incomplete or a line is malformed
  //!
  bool nextEvent(std::vector<Therminator2Particle> & particles, unsigned long long & eventId);
  //! @brief Name of the file. @return name
  const String & fileName() const { return _fileName; }

private:
  String _fileName;            //!< name of the file
  std::ifstream _in;           //!< the file
  long _lineNumber;            //!< number of the last line read
};

//!
//! @brief Task reading THERMINATOR 2.0.3 events from its text output and copying their particles into the current
//! Datum event, to analyse them with the same tasks as the events of Therminator3 (Section 10.2 of the paper).
//!
//! THERMINATOR 2 writes text events with EventFileType = text (or root&text) in events.ini; see Therminator2TextFile
//! for the format.
//!
//! Keys: \<name\>:DataImportPath, a file or a directory (default $DATUM_DATA_IMPORT_PATH); DataImportFile, the pattern of
//! the file names in the directory (default "event*.txt"), searched down to DataImportDepth levels (default 2), the files
//! being read in the order of their paths; PARTICLES, the particles copied:
//!  - "final" (the default): those that did not decay, the final state after the decays of THERMINATOR 2;
//!  - "primordial": those emitted at freeze-out, before any decay, all live (as the particles of Therminator3 before
//!    ParticleDecayerTask);
//!  - "all": all of them, those that decayed not live (as after ParticleDecayerTask).
//! A particle keeps the energy, momentum, time and position of the file. Particles whose PDG code is not in the particle
//! database are skipped and counted (reported by finalize()). A particle is added to the event if it passes the first
//! particle filter of the task, or always if the task has none. The event loop ends (EndOfDataException) when all the
//! files have been read.
//!
class Therminator2EventReader
:
public EventProcessor
{
public:
  //! @brief Particles copied into the Datum events.
  enum Selection { kFinal, kPrimordial, kAll };

  //! @brief Default constructor.
  Therminator2EventReader();
  //! @brief Copy constructor: the configuration and the list of files, not the open file. @param task object to copy
  Therminator2EventReader(const Therminator2EventReader & task);
  //! @brief Destructor.
  virtual ~Therminator2EventReader() {}
  //! @brief Copy assignment: the configuration and the list of files, not the open file. @param task object to copy
  //! @return this object
  Therminator2EventReader & operator=(const Therminator2EventReader & task);
  //! @brief Add the default configuration of the task.
  virtual void setDefaultConfiguration() override;
  //! @brief Initialize the task: find the input files, read PARTICLES.
  //! @throws ConfigurationException if there is no input file or PARTICLES is not final, primordial or all
  virtual void initialize() override;
  //! @brief Read the next event and add its particles to the current event.
  //! @throws EndOfDataException at the end of the input; FileException if an event is incomplete
  virtual void execute() override;
  //! @brief Report the PDG codes skipped, and finalize the task.
  virtual void finalize() override;

  //! @brief Whether a particle is copied for a selection. @param particle particle @param selection selection
  //! @return true if copied
  static bool selected(const Therminator2Particle & particle, Selection selection);
  //! @brief Selection of a name. @param name "final", "primordial" or "all" @param selection result
  //! @return false if the name is not one of them
  static bool selectionOf(const String & name, Selection & selection);
  //! @brief Identifier of the last event read. @return identifier
  unsigned long long eventId() const { return _eventId; }

protected:

  //! @brief Particle type of a PDG code, or null if it is not in the particle database (counted as skipped).
  //! @param pdg PDG code @return type, or null
  ParticleType * particleType(int pdg);
  //! @brief Open the next input file. @return false if there is none left
  bool openNextFile();

  std::vector<String> _inputFileNames;              //!< input files
  unsigned int _nextFileIndex;                      //!< index of the next input file to open
  std::unique_ptr<Therminator2TextFile> _inputFile; //!< current input file (null: none open)
  Selection _selection;                             //!< particles copied
  unsigned long long _eventId;                      //!< identifier of the last event read
  std::vector<Therminator2Particle> _particles;     //!< particles of the last event read
  std::map<int,ParticleType*> _typeOfCode;          //!< particle types of the PDG codes met (null: not in the database)
  std::map<int,long> _skippedCodes;                 //!< particles skipped, per PDG code not in the database
};

} // namespace Datum

#endif
