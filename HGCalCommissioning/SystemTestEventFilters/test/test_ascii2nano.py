import FWCore.ParameterSet.Config as cms
from HGCalCommissioning.SystemTestEventFilters.configure_sysval_raw2digi_cff import *
from HGCalCommissioning.Configuration.configure_sysval_reco_cff import *
from HGCalCommissioning.NanoTools.configure_sysval_nano_cff import *

from Configuration.Eras.Era_Phase2C17I13M9_cff import Phase2C17I13M9 as Era_Phase2
process = cms.Process('RAW2DIGI',Era_Phase2)
process.load("PhysicsTools.NanoAOD.NanoAODEDMEventContent_cff")

process.load('Configuration.Geometry.GeometryExtendedRun4D109Reco_cff')

# USER OPTIONS
from FWCore.ParameterSet.VarParsing import VarParsing
options = VarParsing('standard')
options.output = 'RAW2DIGI.root'
options.register('filetype', 0, VarParsing.multiplicity.singleton, VarParsing.varType.int, "ASCII file type to parse (matching enum in interface/HGCalAsciiRawDataFileReader.h")
options.register('runNANO', True, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                 "also store the flat NANOAOD file")
options.register('runRECO', True, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                 "run HGCalRecHits")
setArgParserForRAW2DIGI(options)
setArgParserForRECO(options)
setArgParserForNANO(options)
options.skipMeta = True
options.parseArguments()
options.skipRecHits = not options.runRECO

#parse options
run = options.run
lumi = options.lumi
era = options.era
inputFiles = [ glob.glob(url) for url in options.files]
print(f'Starting RAW2DIGI of Run={run} Lumi={lumi} with era={era}')
print(f'\t files={inputFiles}')
yamls = {}
print(f'\t yamls dict: {yamls}')

#get appropriate configs for unpacking
import re
groups=re.findall('(.*)/v(\\d+)',options.era)
setup,version = groups[0]
print(f'Setup = {setup} version={version} has the following config')
from HGCalCommissioning.Configuration.SysValEras_cff import getEraConfiguration
eraConfig = getEraConfiguration(era=era, run=run)
print(eraConfig)

#customise mapping
from Geometry.HGCalMapping.hgcalmapping_cff import customise_hgcalmapper
process = customise_hgcalmapper(process, 
                                modules=eraConfig['modules'], 
                                sipmcells=eraConfig['sipmcells'], 
                                offsetfile=eraConfig['offsetfile']
                                )

#customise configurations for unpacking
process.hgcalConfigESProducer = cms.ESSource( # ESProducer to load configurations for unpacker
    'HGCalConfigurationESProducer',
    fedjson=cms.string(eraConfig['fedconfig']), # JSON with FED configuration parameters
    modjson=cms.string(eraConfig['modconfig']), # JSON with ECON-D configuration parameters
    bePassthroughMode=cms.int32(-1),
    cbHeaderMarker=cms.int32(-1),
    slinkHeaderMarker=cms.int32(-1),
    econdHeaderMarker=cms.int32(-1),
    charMode=cms.int32(-1),
    indexSource=cms.ESInputTag('hgCalMappingESProducer','')
)
# process.hgcalConfigParamESProducer = cms.ESProducer( # ESProducer to load configurations parameters from YAML file, like gain
#     'hgcalrechit::HGCalConfigurationESProducer@alpaka',
#     gain=cms.int32(1), # to switch between 80, 160, 320 fC calibration : Discuss with Izaak this line
#     indexSource=cms.ESInputTag('hgCalMappingESProducer',''),
# )


# INPUT
process.maxEvents = cms.untracked.PSet(input=cms.untracked.int32(options.maxEvents))
process.source = cms.Source(
    "HGCalSlinkFromRawECONDSource",
    isRealData=cms.untracked.bool(True),
    runNumber=cms.untracked.uint32(run),
    firstLumiSection=cms.untracked.uint32(lumi),
    maxEventsPerLumiSection=cms.untracked.int32(-1),
    useL1EventID=cms.untracked.bool(True),
    fedId=cms.untracked.uint32(eraConfig['fedId'][0]),
    asciiFileType=cms.untracked.uint32(options.filetype),
    inputs=cms.untracked.vstring(*inputFiles),
    nHalfRocs=cms.untracked.int32(eraConfig['num_halfrocs'])
)
process.rawDataCollector = cms.EDAlias(
    source=cms.VPSet(
        cms.PSet(type=cms.string('FEDRawDataCollection'))
    )
)

#final configuration of digi producer
process.hgcalDigis = cms.EDProducer('HGCalRawToDigi')
# process.MessageLogger.cerr.FwkReport.reportEvery = 1
process.hgcalDigis.src = cms.InputTag('rawDataCollector')
process.hgcalDigis.fedIds = cms.vuint32(*eraConfig['fedId'])

process.outpath = cms.EndPath()

if options.runRECO: 

    process.hgcalCalibParamESProducer = cms.ESProducer( # ESProducer to load calibration parameters from JSON file, like pedestals
        'hgcalrechit::HGCalCalibrationESProducer@alpaka',
        filename=cms.FileInPath(eraConfig['modcalib']),
        filenameEnergyLoss=cms.FileInPath(eraConfig['energyloss']),
        indexSource=cms.ESInputTag('hgCalMappingESProducer',''),
        # mapSource=cms.ESInputTag('hgCalMappingModuleESProducer','')
    )
    process.load('HeterogeneousCore.AlpakaCore.ProcessAcceleratorAlpaka_cfi')
    process.load('HeterogeneousCore.CUDACore.ProcessAcceleratorCUDA_cfi')
    process.hgcalRecHits = cms.EDProducer(
        'alpaka_serial_sync::HGCalRecHitsProducer',
        digis=cms.InputTag('hgcalDigis', ''),
        calibSource=cms.ESInputTag('hgcalCalibParamESProducer', ''),
        n_hits_scale=cms.int32(1),
        n_blocks=cms.int32(1024),
        n_threads=cms.int32(4096)
    )
    process = configureRECOStep(process, options)
    # reco_step from configureRECOStep depends on digi - and the rest is named process.p
    if hasattr(process, "reco_step"):
        delattr(process, "reco_step")
    process.p = cms.Path(
        process.hgcalDigis *             # RAW -> DIGI
        process.hgcalRecHits           # DIGI -> RECO (RecHit calibrations)
    )
    outputFile = f"RAW2RECO_numEvent{options.maxEvents}.root"
    process.output = cms.OutputModule(
        'PoolOutputModule',
        fileName=cms.untracked.string(outputFile),
        outputCommands=cms.untracked.vstring(
        "drop *",
        "keep HGCalTestSystem*_*_*_*",
        "keep FEDRawDataCollection_*_*_*",
        "keep *SoA*_*_*_*",
        ),
        #SelectEvents=cms.untracked.PSet(SelectEvents=cms.vstring('p'))
    )
else:
    process.p = cms.Path(process.hgcalDigis)
    outputFile = f"RAW2DIGI_numEvent{options.maxEvents}.root"
    process.output = cms.OutputModule(
        "PoolOutputModule",
        fileName=cms.untracked.string(outputFile),
        outputCommands=cms.untracked.vstring(
            'drop *',
            'keep HGCalTestSystem*_*_*_*',
            'keep *RawData*_*_*_*',
            'keep *SoA*_*_*_*',
        ),
        SelectEvents=cms.untracked.PSet(SelectEvents=cms.vstring('p'))
    )
process.outpath += process.output

if options.runNANO:
    nanoOutputFile = os.path.join(os.path.dirname(outputFile),f"nano_{os.path.basename(outputFile)}")
    process.load('HGCalCommissioning.NanoTools.hgCalNanoTableProducer_cfi')
    process.load('HGCalCommissioning.NanoTools.hgCalRunFEDReadoutSequence_cfi')
    process.hgcalNanoFlatTable = cms.EDProducer(
        'HGCalNanoTableProducer',
        metadata=cms.InputTag('rawMetaDataCollector', ''), #, 'LHC'),
        digis=cms.InputTag('hgcalDigis', '', 'RAW2DIGI'),
        rechits=cms.InputTag('hgcalRecHits', ''),
        skipDigi=cms.bool(False),
        skipRecHits=cms.bool(options.skipRecHits) # skip DIGI -> RECO for DQM only
    )
    process.hgcalNanoRunFlatTable = cms.EDProducer(
        'HGCalRunFEDReadoutSequence', # Run tables
    )
    process.p *= process.hgcalNanoFlatTable # DIGI -> NANO (flat table)
    process.p *= process.hgcalNanoRunFlatTable # run SoA -> NANO (flat run table)

    process.NANOAODoutput = cms.OutputModule(
        'NanoAODOutputModule',
        compressionAlgorithm=cms.untracked.string('LZMA'),
        compressionLevel=cms.untracked.int32(9),
        dataset=cms.untracked.PSet(
        dataTier=cms.untracked.string('NANOAOD'),
        filterName=cms.untracked.string('')
        ),
        fileName=cms.untracked.string(nanoOutputFile),
        outputCommands=cms.untracked.vstring(
        "drop *",
        "keep nanoaodFlatTable_*Table_*_*",
        )
    )
    process.outpath += process.NANOAODoutput
