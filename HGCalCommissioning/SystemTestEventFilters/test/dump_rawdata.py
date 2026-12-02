import FWCore.ParameterSet.Config as cms
from FWCore.ParameterSet.VarParsing import VarParsing

process = cms.Process("TESTrawData")

options = VarParsing('standard')
options.register( 'fedId', [2001], VarParsing.multiplicity.list, VarParsing.varType.int, "FED IDs")
options.register( 'skip', 0, VarParsing.multiplicity.singleton, VarParsing.varType.int, "skip this number of events")
options.parseArguments()

process.maxEvents = cms.untracked.PSet(input=cms.untracked.int32(options.maxEvents))

process.source = cms.Source("PoolSource",
                            fileNames = cms.untracked.vstring(*options.files),
                            skipEvents = cms.untracked.uint32(options.skip)
                            )

process.dump = cms.EDAnalyzer("DumpFEDRawDataProduct",
                              label=cms.untracked.InputTag('rawDataProducerRepacked'),
                              feds=cms.untracked.vint32(*options.fedId),
                              dumpPayload=cms.untracked.bool(True),
                              usePhase2=cms.untracked.bool(True)
                              )
process.p = cms.Path(process.dump)
