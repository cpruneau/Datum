/* **********************************************************************
 * Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
 * All rights reserved.
 *
 * For the licensing terms see LICENSE.
 *
 * Author: Claude Pruneau,   04/01/2024
 *
 * *********************************************************************/
#ifndef DATUM__PtPtAnalyzer
#define DATUM__PtPtAnalyzer
#include <vector>
#include "EventProcessorHistos.hpp"
#include "PtPtHistos.hpp"

namespace Datum
{

//!
//! @brief Task measuring event-by-event transverse-momentum correlators of orders 1 to 4 and multiplicity factorial
//! moments, as functions of an event variable (see PtPtHistos for the method).
//!
//! The task has a folder (PtPtHistos) per event filter e and particle filter p, at index e*nPF + p. For each accepted
//! event filter and particle filter, execute() passes the transverse momenta of the particles accepted by the particle
//! filter, with their weights (the inverse of their efficiency when particle efficiencies are configured, 1 otherwise),
//! to the folder, as a function of the event class variable (see EventProcessor::getEvtClassValue()). The correlators
//! and cumulants are computed in a later job by PtPtDerivedCalculator.
//!
class PtPtAnalyzer
:
public EventProcessorHistos<PtPtHistos,1>
{
public:
  //! @brief Default constructor.
  PtPtAnalyzer();
  //! @brief Copy constructor. @param task task to copy
  PtPtAnalyzer(const PtPtAnalyzer & task);
  //! @brief Destructor.
  virtual ~PtPtAnalyzer() {}
  //! @brief Copy assignment. @param task task to copy @return this task
  PtPtAnalyzer & operator=(const PtPtAnalyzer & task);
  //! @brief Add the default configuration: that of EventProcessorHistos, the histogram binning and the pT reference.
  virtual void setDefaultConfiguration() override;
  //! @brief Analyze the current event (see the class description).
  //! @throws Exception if there are fewer folders than combinations of filters
  virtual void execute() override;

protected:
  std::vector<double> _pt;       //!< transverse momenta of the accepted particles (reused)
  std::vector<double> _weights;  //!< their weights (reused)
};

} // namespace Datum

#endif /* DATUM__PtPtAnalyzer */
