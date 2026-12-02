import FWCore.ParameterSet.Config as cms
from FWCore.ParameterSet.VarParsing import VarParsing

def setArgParserForNANO(options : VarParsing, skipRecHitsDefault : bool = False, outputDefault : str = 'NANO.root', skipLCDefault : bool = False):
    
    """sets the options needed to parse commandline arguments for the NANO step"""

    options.output = outputDefault

    if not options.has_key('era'):
        options.register('era', None, VarParsing.multiplicity.singleton, VarParsing.varType.string,
                         "reconstruction era")
    if not options.has_key('run'):
        options.register('run', None, VarParsing.multiplicity.singleton, VarParsing.varType.int,
                         "run number")
    options.register('skipRecHits', skipRecHitsDefault, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                     "skip RecHits table")
    if not options.has_key('skipLC'):
        options.register('skipLC', skipLCDefault, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                         "skip layer clusters table")
    options.register('skipMeta', False, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                     "skip metadata table")
    options.register('skipECON', False, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                     "skip ECON table")
    options.register('isSimulation', False, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                     "adapt for simulated samples")
    options.register('modmap', None, VarParsing.multiplicity.singleton, VarParsing.varType.string,
                     "use instead this module mapper file")
    return options
    
def configureNANOStep(process, options, maxThreads : int = 4):
    
    """adds the needed configuration for the NANO output"""

    
    # OPTIONS
    process.options = cms.untracked.PSet(
        IgnoreCompletely = cms.untracked.vstring(),
        Rethrow = cms.untracked.vstring(),
        TryToContinue = cms.untracked.vstring(),
        accelerators = cms.untracked.vstring('*'),
        allowUnscheduled = cms.obsolete.untracked.bool,
        canDeleteEarly = cms.untracked.vstring(),
        deleteNonConsumedUnscheduledModules = cms.untracked.bool(True),
        dumpOptions = cms.untracked.bool(False),
        emptyRunLumiMode = cms.obsolete.untracked.string,
        eventSetup = cms.untracked.PSet(
            forceNumberOfConcurrentIOVs = cms.untracked.PSet(
                allowAnyLabel_=cms.required.untracked.uint32
            ),
            numberOfConcurrentIOVs = cms.untracked.uint32(0)
        ),
        fileMode = cms.untracked.string('FULLMERGE'),
        holdsReferencesToDeleteEarly = cms.untracked.VPSet(),
        makeTriggerResults = cms.obsolete.untracked.bool,
        modulesToCallForTryToContinue = cms.untracked.vstring(),
        modulesToIgnoreForDeleteEarly = cms.untracked.vstring(),
        numberOfConcurrentLuminosityBlocks = cms.untracked.uint32(0),
        numberOfConcurrentRuns = cms.untracked.uint32(1),
        numberOfStreams = cms.untracked.uint32(0),
        numberOfThreads = cms.untracked.uint32(maxThreads),
        printDependencies = cms.untracked.bool(False),
        sizeOfStackForThreadsInKB = cms.optional.untracked.uint32,
        throwIfIllegalParameter = cms.untracked.bool(True),
        wantSummary = cms.untracked.bool(False)
    )

    # production Info
    process.configurationMetadata = cms.untracked.PSet(
        annotation = cms.untracked.string('NANO nevts:-1'),
        name = cms.untracked.string('Applications'),
        version = cms.untracked.string('$Revision: 1.19 $')
    )

    # output definition
    process.NANOAODoutput = cms.OutputModule("NanoAODOutputModule",
                                             compressionAlgorithm = cms.untracked.string('ZSTD'),
                                             compressionLevel = cms.untracked.int32(5),
                                             dataset = cms.untracked.PSet(
                                                 dataTier = cms.untracked.string('NANOAOD'),
                                                 filterName = cms.untracked.string('')
                                             ),
                                             fileName = cms.untracked.string(options.output),
                                             outputCommands = process.NANOAODEventContent.outputCommands
                                             )
    
    # additional output definition
    process.load('HGCalCommissioning.NanoTools.hgcSysValNano_cff')
    process.hgCalRecoTable.skipRecHits = cms.bool(options.skipLC)
    process.hgCalRecoTable.skipRecHits = cms.bool(options.skipRecHits)
    process.hgCalDigiTable.skipMeta = cms.bool(options.skipMeta)
    process.hgCalDigiTable.skipECON = cms.bool(options.skipECON)
    if options.has_key('enableTPGemulator') and options.enableTPGemulator:
        process.hgcSysValNanoTask.add(process.hgCalTriggerDigiEmulTable)
    process.diginano_path = cms.Path(process.hgcSysValNanoTask)
    process.diginano_sim_path = cms.Path(process.hgcSimDigiNanoTask)
    process.reconano_path = cms.Path(process.hgcRecoNanoTask)

    # end steps and Schedule definition
    process.load('SimGeneral.HepPDTESSource.pythiapdt_cfi')
    process.load('Configuration.EventContent.EventContent_cff')
    process.load('Configuration.StandardSequences.EndOfProcess_cff')    
    process.endjob_step = cms.EndPath(process.endOfProcess)
    process.NANOAODoutput_step = cms.EndPath(process.NANOAODoutput)
    process.maxEvents.output = cms.optional.untracked.allowed(cms.int32,cms.PSet)
    if options.isSimulation:
        process.schedule = cms.Schedule(process.diginano_sim_path)
    else:
        process.schedule = cms.Schedule(process.diginano_path,process.reconano_path)
    process.schedule.append(process.endjob_step)
    process.schedule.append(process.NANOAODoutput_step)

    # add pat algos tools task (probably not needed for SysVal...)
    from PhysicsTools.PatAlgos.tools.helpers import associatePatAlgosToolsTask
    associatePatAlgosToolsTask(process)

    # add early deletion of temporary data products to reduce peak memory need
    from Configuration.StandardSequences.earlyDeleteSettings_cff import customiseEarlyDelete
    process = customiseEarlyDelete(process)

    return process
