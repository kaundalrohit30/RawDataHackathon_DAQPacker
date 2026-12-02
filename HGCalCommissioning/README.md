# HGCAL commissioning tools [![pipeline status](https://gitlab.cern.ch/hgcal-dpg/hgcal-comm/badges/master/pipeline.svg)](https://gitlab.cern.ch/hgcal-dpg/hgcal-comm/-/commits/master) [![documentation](https://img.shields.io/badge/docs-hgcaldocs-success)](https://hgcaldocs.web.cern.ch/RawDataHandling/intro/)

This repository holds CMSSW-based tools for HGCAL commissioning using CMSSW >=15X.

The aim is to collect producers/analyzers etc., which are used to assist in the commissioning phase of HGCAL but which do not necessarily need to be present in release. 

The code is kept as simple and up-to-date as possible such that one can compile it on top of the latest release by doing

```bash
#get latest stable release, e.g.
cmsrel CMSSW_16_1_0_pre4
cd CMSSW_16_1_0_pre4/src
cmsenv
scram-venv
cmsenv

#this repository
git clone https://gitlab.cern.ch/hgcal-dpg/hgcal-comm.git HGCalCommissioning

#calibration files (no compilation needed though)
git clone https://gitlab.cern.ch/hgcal-dpg/calibrations.git HGCalCommissioning/Calibrations

#compile
scram b -j

#additional packages for calibration loops (will be within $CMSSW_BASE/venv)
python3 -m pip install -r docker/requirements_pcl.txt --no-cache-dir

```

If you are only interested in a specific tool you can do a sparse checkout.
An example is given in [here](LocalProduction/test/README.md).

A brief description of the sub-directories is made in the following table

| Sub-directory    | Contents |
| -------- | ------- |
| docker | Configuration files for docker + requirements (python packages) |
| SystemTestEventFilters  | Event filters to convert raw binary data from system tests to DIGIs |
| LocalCalibration  | Analysis scripts to produce level-0 calibration quantities/cond files |
| Configuration | Standard workflows (CMSSW cfg and snakemake files) and module maps |
| NanoTools | Customized NANO producer for DPG purposes |
| DQM | Implement here that plot that everyone wants to see |
| LocalProduction | Some basic scripts to produce samples with standard CMSSW |

This repository is complemented by [`hgcal-dpg/calibrations`](https://gitlab.cern.ch/hgcal-dpg/calibrations) which contains the calibration & configuration JSON files for the offline.

For developers: please fork and create a new branch for developments. When ready prepare a merge request.
The CI/CD pipelines will attempt to compile the code and create a new dockerfile. In addition they'll run a static analysis.
The merge request will be accepted only if the pipeline succeeds.

More info @ [hgcaldocs website](https://hgcaldocs.web.cern.ch/RawDataHandling/intro/) !
