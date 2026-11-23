# ClusterCovStudy (plugins/ClusterCovStudy.cc): crystal content and covariance of the photon clusters, MINIAOD.
#   cmsRun clusterCov_cfg.py [maxEvents=-1] [inputFiles=...] [outputFile=clusterCov.root]
# Default input: the local B_s -> mu mu gamma MINIAOD test file (RadiativeAnalysis test sample bsmmg_miniaod).
import FWCore.ParameterSet.Config as cms
from FWCore.ParameterSet.VarParsing import VarParsing
from Configuration.Eras.Era_Run3_cff import Run3

options = VarParsing('analysis')
options.setDefault('outputFile', 'clusterCov.root')
options._tagOrder = []   # no '_numEventN' suffix in the output file name
options.parseArguments()

process = cms.Process('CLUSTERCOV', Run3)
process.load('FWCore.MessageLogger.MessageLogger_cfi')
process.MessageLogger.cerr.FwkReport.reportEvery = 5000
process.load('Configuration.Geometry.GeometryDB_cff')
process.load('Configuration.StandardSequences.MagneticField_cff')
process.load('Configuration.StandardSequences.FrontierConditions_GlobalTag_cff')
from Configuration.AlCa.GlobalTag import GlobalTag
process.GlobalTag = GlobalTag(process.GlobalTag, '130X_mcRun3_2022_realistic_v5', '')

files = options.inputFiles or ['file:/eos/user/s/sslawins/testing_mc/BsTo2MuG_miniaod.root']
process.source = cms.Source('PoolSource', fileNames=cms.untracked.vstring(files))
process.maxEvents = cms.untracked.PSet(input=cms.untracked.int32(options.maxEvents))
process.TFileService = cms.Service('TFileService', fileName=cms.string(options.outputFile))

process.clusterCov = cms.EDAnalyzer('ClusterCovStudy',
    genParticles=cms.InputTag('prunedGenParticles'),
    photons=cms.InputTag('slimmedPhotons'),
    ebRecHits=cms.InputTag('reducedEgamma', 'reducedEBRecHits'),
    eeRecHits=cms.InputTag('reducedEgamma', 'reducedEERecHits'),
    minPt=cms.double(5.0),
    w0=cms.double(4.7),
)
process.p = cms.Path(process.clusterCov)
