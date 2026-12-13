#!/usr/bin/env python3
"""Workflows of the PYTHIA benchmark, made from a workflow written by RunDatum.py.

    MakeDatumWorkflows.py source.xml outputDirectory nEvents [nEvents ...]

From the source workflow (by default projects/Pythia/pp_13.7TeV/RunPythia.xml) it keeps the event processing stage
(the task "Workflow") and, in its event loop, the PYTHIA generator and the ParticleSingleAnalyzer only (pair analyzers
and the other stages are removed). For each number of events it writes two workflows:

    analyzer_<n>.xml     PythiaEventGenerator + ParticleSingleAnalyzer
    generator_<n>.xml    PythiaEventGenerator alone (the cost of generating the events inside Datum)

and the settings of the generator, as a PYTHIA command file read by PythiaBench (the references of the benchmark):

    settings.cmnd        beams, energy, seed and the options of the generator of the workflow
"""
import copy
import os
import sys
import xml.etree.ElementTree as ET

KEEP_IN_LOOP = {"Datum::PythiaEventGenerator", "Datum::ParticleSingleAnalyzer"}


def parameter(group, name):
    """Text of the PARAMETER `name` directly in `group` (None if absent)."""
    for p in group.findall("PARAMETER"):
        if p.get("name") == name:
            return (p.text or "").strip()
    return None


def set_parameter(group, name, value):
    for p in group.findall("PARAMETER"):
        if p.get("name") == name:
            p.text = str(value)
            return
    raise KeyError(f"no parameter {name} in group {group.get('name')}")


def child_group(element, name):
    for g in element.findall("GROUP"):
        if g.get("name") == name:
            return g
    raise KeyError(f"no group {name} in {element.get('name')}")


def find_task(element, class_name):
    for t in element.iter("TASK"):
        if t.get("class") == class_name:
            return t
    raise KeyError(f"no task of class {class_name}")


def workflow(source_root, n_events, with_analyzer, output_file):
    root = copy.deepcopy(source_root)
    tasks = root.findall("TASK")
    stage = next(t for t in tasks if t.get("name") == "Workflow")
    for t in tasks:
        if t is not stage:
            root.remove(t)
    set_parameter(child_group(stage, "JOB"), "OUTPUT_FILE", output_file)
    loop = find_task(stage, "Datum::EventIterator")
    keep = KEEP_IN_LOOP if with_analyzer else {"Datum::PythiaEventGenerator"}
    for t in list(loop.findall("TASK")):
        if t.get("class") not in keep:
            loop.remove(t)
    set_parameter(child_group(child_group(loop, "EVENT"), "REQUESTED"), "N", n_events)
    return root


# The presets of PythiaEventGenerator::initialize() (src/models/Pythia/PythiaEventGenerator.cpp), in its order: keep
# these lists in step with that file.
QCDCR = ["MultiPartonInteractions:pT0Ref = 2.15", "BeamRemnants:remnantMode = 1", "BeamRemnants:saturation = 5",
         "ColourReconnection:mode = 1", "ColourReconnection:allowDoubleJunRem = off", "ColourReconnection:m0 = 0.3",
         "ColourReconnection:allowJunctions = on", "ColourReconnection:junctionCorrection = 1.2",
         "ColourReconnection:timeDilationMode = 2", "ColourReconnection:timeDilationPar = 0.18"]
ROPES = ["Ropewalk:RopeHadronization = on", "Ropewalk:doShoving = on", "Ropewalk:doFlavour = on", "Ropewalk:tInit = 1.5",
         "Ropewalk:deltat = 0.05", "Ropewalk:tShove = 0.1", "Ropewalk:gAmplitude = 0.", "Ropewalk:r0 = 0.5",
         "Ropewalk:m0 = 0.2", "Ropewalk:beta = 0.1", "PartonVertex:setVertex = on", "PartonVertex:protonRadius = 0.7",
         "PartonVertex:emissionWidth = 0.1"]
SHOVING = ["Ropewalk:RopeHadronization = on", "Ropewalk:doShoving = on", "Ropewalk:doFlavour = off",
           "Ropewalk:tInit = 1.5", "Ropewalk:rCutOff = 10.0", "Ropewalk:limitMom =  on", "Ropewalk:pTcut = 2.0",
           "Ropewalk:deltat = 0.1", "Ropewalk:deltay = 0.1", "Ropewalk:tShove = 1.", "Ropewalk:gAmplitude = 10.0",
           "Ropewalk:gExponent = 1.0", "Ropewalk:r0 = 0.41", "Ropewalk:m0 = 0.2", "PartonVertex:setVertex = on",
           "PartonVertex:protonRadius = 0.7", "PartonVertex:emissionWidth = 0.1"]


def settings(source_root):
    """PYTHIA commands equivalent to the parameters of the PythiaEventGenerator of the workflow, in the order in which
    PythiaEventGenerator applies them: beams, seed, presets (QCD colour reconnection, ropes, shoving), pT-hat range,
    then the free-form options."""
    g = find_task(source_root, "Datum::PythiaEventGenerator")
    beams = child_group(g, "Beams")
    frame = parameter(beams, "frameType")
    lines = ["! Settings of the PythiaEventGenerator of the benchmark workflow (written by MakeDatumWorkflows.py)",
             f"Beams:idA = {parameter(beams, 'idA')}",
             f"Beams:idB = {parameter(beams, 'idB')}",
             f"Beams:frameType = {frame}"]
    if frame == "1":
        lines.append(f"Beams:eCM = {parameter(beams, 'eCM')}")
    else:
        lines += [f"Beams:eA = {parameter(beams, 'eA')}", f"Beams:eB = {parameter(beams, 'eB')}"]
    if parameter(g, "SetSeed") == "true":
        lines += ["Random:setSeed = on", f"Random:seed = {parameter(g, 'SeedValue')}"]
    qcdcr, ropes, shoving = (parameter(g, n) == "true" for n in ("UseQCDCR", "UseRopes", "UseShoving"))
    if qcdcr:
        lines += QCDCR
        if not ropes:
            lines.append("Ropewalk:RopeHadronization = off")
    if qcdcr and ropes:
        lines += ROPES
    if shoving:
        lines += SHOVING
    for name, setting in (("PTHAT_MIN", "PhaseSpace:pTHatMin"), ("PTHAT_MAX", "PhaseSpace:pTHatMax")):
        value = parameter(g, name)
        if value is not None and float(value) >= 0:
            lines.append(f"{setting} = {value}")
    k = 0
    while True:
        option = parameter(g, f"Option{k}")
        if option is None:
            break
        if option and "none" not in option:
            lines.append(option)
        k += 1
    return "\n".join(lines) + "\n"


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 1
    source, out_dir, counts = sys.argv[1], sys.argv[2], [int(n) for n in sys.argv[3:]]
    os.makedirs(out_dir, exist_ok=True)
    tree = ET.parse(source)
    root = tree.getroot()
    for n in counts:
        for with_analyzer, kind in ((True, "analyzer"), (False, "generator")):
            w = workflow(root, n, with_analyzer, f"bench_{kind}_{n}.datum")
            ET.ElementTree(w).write(os.path.join(out_dir, f"{kind}_{n}.xml"), encoding="UTF-8", xml_declaration=True)
    with open(os.path.join(out_dir, "settings.cmnd"), "w") as f:
        f.write(settings(root))
    print(f"Workflows and settings.cmnd written in {out_dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
