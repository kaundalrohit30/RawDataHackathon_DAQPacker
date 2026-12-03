# Calibrations

This is a repository of json files used for the calibration / configuration of the offline reconstruction.
The files were automatically generated using the [hgcal-comm:LocalCalibration](https://gitlab.cern.ch/hgcal-dpg/hgcal-comm/-/tree/master/LocalCalibration?ref_type=heads) scripts and are kept separately in this repository.

## Updating the config files

If there is a new set of files they can be added maintaining the naming convention and bumping the version number at each time. The files should be placed in the following locations:

* `{SETUP}/maps` - module locator, cell maps and such
* `{SETUP}/config` - online configuration of DAQ and TRG (FED or ECONs) 
* `{SETUP}/calib` - CMSSW calibrations (pedestals, rec hit scales, energy loss etc.)

After adding the files to the location desired you need to update the `eras_map.json` which is in the main directory.
The structure of this file is as follows:

```json
[
  {
    "Era":"<ERA NAME>",
    "Description":"<TL;DR DESCRIBING THE ERA>",
    "Versions": {
      "v1": {
         "OnlineEra":"<ONLINE ERA NAME>",
         "Modules":"<PATH TO MODULE LOCATOR>",
         "Description":<ADDITIONAL DESCRIPTION FOR THIS VERSION (OPT)>",
         "SiCells":"<PATH TO SI CELL MAPPER (OPT)>",
         "SiPMCells":"<PATH TO SIPM CELL MAPPER (OPT)>"
       }
    },
    "OnlineConfig":
     [
       { 
         "Type":"<TYPE>", 
         "Payload":"<PATH TO TYPE CONFIG>", 
         "Run":<FIRST RUN VALID (OPT)>, 
         "IOVStart":<FIRST LS VALID (OPT)>, 
         "IOVEnd":<LAST LS VALID (OPT)>
       },
       ...
    ],
    "RecoConfig": 
    [
       { 
         "Type":"<TYPE>", 
         "Payload":"<PATH TO TYPE CONFIG>", 
         "Run":<FIRST RUN VALID (OPT)>, 
         "IOVStart":<FIRST LS VALID (OPT)>, 
         "IOVEnd":<LAST LS VALID (OPT)>
       },
       ...
    ]
 },
 ]
 ```

 Please add your new files to the appropriate location in the file. Notice that: 
 
 * changes in the baseline maps must be accompanied by a change in the era or in the era version
 * changes in the reco or online config need to be accompanied by a change in the Run number or in the IOV

 Further details can be found in [hgcaldocs](https://hgcaldocs.web.cern.ch/RawDataHandling/era_config_sysval/)




## Setups available

The directories correspond to different system test setups:

| Setup | Description |
| ----- | ----- |
| SepTB2024 | calibration parameters for the September test beam. CalPulse only available for the first two layers (6 modules) |
| P5 | Cassette testing at P5 |
| FNAL | Fermilab cassette testing |
| B27 | ESR2 configurations |
| TB2025 | 2025 testbeams (v1 = MagnetTest, v2+ = September) |
| TB2026 | 2026 testbeams (PS/SPS) |

If you prefer to download only a setup you can do as follows:

```shell
git clone --no-checkout https://gitlab.cern.ch/hgcal-dpg/calibrations.git HGCalCommissioning/Calibrations
cd HGCalCommissioning/Calibrations
git sparse-checkout set ${MySetup} #substitute ${MySetup} with a value from the table below
git reset --hard HEAD
cd -
```
