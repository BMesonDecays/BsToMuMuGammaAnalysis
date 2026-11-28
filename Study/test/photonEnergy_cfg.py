# PhotonEnergyStudy (plugins/PhotonEnergyStudy.cc): energy response of the B_s -> mu mu gamma signal photon for all
# photon / supercluster energy estimates, vs the generated energy.
#   cmsRun photonEnergy_cfg.py [format=miniaod|aod] [maxEvents=-1] [inputFiles=...] [outputFile=photonEnergy.root]
# Default input: the local B_s -> mu mu gamma MINIAOD test file (RadiativeAnalysis test sample bsmmg_miniaod).
import FWCore.ParameterSet.Config as cms
from FWCore.ParameterSet.VarParsing import VarParsing
from Configuration.Eras.Era_Run3_cff import Run3

options = VarParsing('analysis')
options.register('format', 'miniaod', VarParsing.multiplicity.singleton, VarParsing.varType.string,
                 'input format: miniaod (slimmedPhotons) or aod (gedPhotons)')
options.setDefault('outputFile', 'photonEnergy.root')
options._tagOrder = []   # no '_numEventN' suffix in the output file name
options.parseArguments()

process = cms.Process('PHOTONENERGY', Run3)
process.load('FWCore.MessageLogger.MessageLogger_cfi')
process.MessageLogger.cerr.FwkReport.reportEvery = 5000

files = options.inputFiles or ['file:/eos/user/s/sslawins/testing_mc/BsTo2MuG_miniaod.root']
process.source = cms.Source('PoolSource', fileNames=cms.untracked.vstring(files))
process.maxEvents = cms.untracked.PSet(input=cms.untracked.int32(options.maxEvents))
process.TFileService = cms.Service('TFileService', fileName=cms.string(options.outputFile))

if options.format == 'miniaod':
    tags = dict(genParticles='prunedGenParticles', stableGenParticles='packedGenParticles',
                photons='slimmedPhotons', ebRecHits=('reducedEgamma', 'reducedEBRecHits'),
                eeRecHits=('reducedEgamma', 'reducedEERecHits'), pileup='slimmedAddPileupInfo',
                vertices='offlineSlimmedPrimaryVertices')
elif options.format == 'aod':
    tags = dict(genParticles='genParticles', stableGenParticles='genParticles', photons='gedPhotons',
                ebRecHits=('reducedEcalRecHitsEB',), eeRecHits=('reducedEcalRecHitsEE',), pileup='addPileupInfo',
                vertices='offlinePrimaryVertices')
else:
    raise ValueError('format must be miniaod or aod')
tags = {k: cms.InputTag(*v) if isinstance(v, tuple) else cms.InputTag(v) for k, v in tags.items()}

process.photonEnergy = cms.EDAnalyzer('PhotonEnergyStudy',
    rho=cms.InputTag('fixedGridRhoFastjetAll'),
    maxDR=cms.double(0.1),
    **tags
)
process.p = cms.Path(process.photonEnergy)
