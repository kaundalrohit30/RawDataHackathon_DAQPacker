import FWCore.ParameterSet.Config as cms
from FWCore.ParameterSet.VarParsing import VarParsing
import json
import rich
import glob
import os

def setArgParserForRAW2DIGI(options : VarParsing):
    """sets the options needed to parse commandline arguments for the RAW2DIGI step"""
    
    options.register('run', None, VarParsing.multiplicity.singleton, VarParsing.varType.int,
                     "run number")
    options.register('lumi', None, VarParsing.multiplicity.singleton, VarParsing.varType.int,
                     "first lumi section")
    options.register('era', None, VarParsing.multiplicity.singleton, VarParsing.varType.string,
                     "reconstruction era")    
    options.register('enableTPGunpacker', False,
                     VarParsing.multiplicity.singleton, VarParsing.varType.bool, "unpack also TPGs")
    options.register('enableTPGemulator', False,
                     VarParsing.multiplicity.singleton, VarParsing.varType.bool, "enable TPG emulation")
    options.register('yamls',None,
                     VarParsing.multiplicity.singleton, VarParsing.varType.string, "input Trigger link file")
    options.register('buBaseDirsNumStreams',
                     [],
                     VarParsing.multiplicity.list, VarParsing.varType.int,
                     "List of the number of stream for each BU dir")
    options.register('buBaseDirsStreamIDs',
                     [],
                     VarParsing.multiplicity.list, VarParsing.varType.int,
                     "List of stream (source) IDs")
    options.register('sourceIdentifier',
                     'source',  # default value
                     VarParsing.multiplicity.singleton, VarParsing.varType.string,
                     "BU base directory")
    options.register('fuBaseDir',
                     'local_daq',  # default value
                     VarParsing.multiplicity.singleton, VarParsing.varType.string,
                     "FU base directory")
    options.register('overrideRangeLS',
                     [],  # default value (empty list = all)
                     VarParsing.multiplicity.list, VarParsing.varType.int,
                     "Process these lumi sections")
    return options

def configureRAW2DIGIStep(process, options, eraConfig : dict):
    
    # get the options
    run = options.run
    lumi = options.lumi
    era = options.era
    inputFiles = [ glob.glob(url) for url in options.files]
    if len(inputFiles)<0:
        raise ValueError('Missing input files')
    print(f'Starting RAW2DIGI of Run={run} Lumi={lumi} with era={era}')
    print(f'\t files={inputFiles}')
    yamls = json.loads(options.yamls.replace("'", '"'))
    print(f'\t yamls dict:')
    rich.print(yamls)
    print(f'\t TPG unpacker={options.enableTPGunpacker}')

    # INPUT
    process.maxEvents = cms.untracked.PSet(input=cms.untracked.int32(options.maxEvents))

    buBaseDir = os.path.dirname(options.files[0])
        
    #file lock/director
    process.EvFDaqDirector = cms.Service(
        "EvFDaqDirector",
        useFileBroker=cms.untracked.bool(True),
        fileBrokerHostFromCfg=cms.untracked.bool(False),
        fileBrokerHost=cms.untracked.string("htcp40.cern.ch"),
        runNumber=cms.untracked.uint32(run),
        baseDir=cms.untracked.string(options.fuBaseDir),
        buBaseDir=cms.untracked.string(buBaseDir),
        buBaseDirsAll=cms.untracked.vstring(buBaseDir),
        directorIsBU=cms.untracked.bool(False),
        buBaseDirsNumStreams=cms.untracked.vint32(*options.buBaseDirsNumStreams),
        buBaseDirsStreamIDs=cms.untracked.vint32(*options.buBaseDirsStreamIDs),
        sourceIdentifier=cms.untracked.string(options.sourceIdentifier)
    )

    #define the DAQ source
    process.source = cms.Source("DAQSource",
                                keepRawFiles = cms.untracked.bool(True),
                                fileDiscoveryMode=cms.untracked.bool(True),
                                testing=cms.untracked.bool(True),
                                dataMode=cms.untracked.string("DTH"),
                                verifyChecksum=cms.untracked.bool(False),
                                useL1EventID=cms.untracked.bool(False),
                                eventChunkBlock=cms.untracked.uint32(100),
                                eventChunkSize=cms.untracked.uint32(1000),
                                maxChunkSize=cms.untracked.uint32(15000),
                                numBuffers=cms.untracked.uint32(3),
                                maxBufferedFiles=cms.untracked.uint32(2),
                                )
    
    #limit to a specific lumi section
    if len(options.overrideRangeLS)>0:
        process.source.overrideRangeLS=cms.untracked.vuint32(*options.overrideRangeLS)
        
    process.FastMonitoringService = cms.Service("FastMonitoringService",
                                                sleepTime=cms.untracked.int32(1)
                                                )

    #start the RAW2DIGI producer for DAQ
    process.hgcalDigis = cms.EDProducer('HGCalRawToDigi')
    process.hgcalDigis.src = cms.InputTag('rawDataCollector')

    # !!! WARNING !!!! test system trig time/MCP/timing in info : this is a bit hardcoded...
    #1600 was used in the test beam, in the CAF, it's no longer the trigger fed but the triggrigator board
    #we are assuming it will remain as the largest FED number 
    tfed = 1600 if 1600 in options.buBaseDirsStreamIDs else max(options.buBaseDirsStreamIDs)
    print(f'Trigger fed is {tfed}')
    tfedId = eraConfig.get('tfedId',[tfed,tfed,tfed])
    tfedType = eraConfig.get('tfedType',[0,1,2])
    process.hgcalTrigTimeProducer = cms.EDProducer(
        'HGCalTrigTimeProducer',
        tfedId = cms.vuint32(*tfedId),
        tfedType = cms.vuint32(*tfedType),
    )

    #process path
    process.raw2digi_step = cms.Path(process.hgcalDigis+process.hgcalTrigTimeProducer)

    #metadata (scan configuration)
    process.hgcalMetaDataProducer = cms.EDProducer(
        'HGCalMetaDataProducer',
        tfedId = cms.uint32(tfed),
        nwords = cms.uint32(0), # 64b words (incl. header marker); 0 = take size from header        
    )
    process.raw2digi_step *= process.hgcalMetaDataProducer

    #start the RAW2DIGI producer for TPG
    if options.enableTPGunpacker:
        process.hgcalDigisTrigger = cms.EDProducer('HGCalRawToDigiTrigger',)
        process.hgcalDigisTrigger.src = cms.InputTag('rawDataCollector')
        process.raw2digi_step.insert(-1, process.hgcalDigisTrigger )

    #enable the TPG emulation
    if options.enableTPGemulator:
        print('TPG emulator is enabled for this run')
        process.triggerEmulator = cms.EDProducer('HGCalTriggerEmulator', src = cms.InputTag('hgcalDigis')) #EMULATOR
        process.raw2digi_step.insert(-1, process.triggerEmulator )
        
    return process

