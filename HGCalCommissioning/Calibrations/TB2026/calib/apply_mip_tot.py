import os, re
import json
import numpy as np


mod_names = [
  "ML_F3WC_IH0180",
  "ML_F3WC_IH0182",
  "ML_F3WC_IH0190",
  "ML_F3WC_IH0191",
  "ML_F3WC_IH0192",
  "ML_F3WC_IH0194",
  "ML_F3WC_IH0196",
  "ML_F3WC_IH0197",
  "ML_F3WC_IH0198",
  "ML_F3WD_IH0241",
  "ML_F3WD_IH0266",
  "TL_L44S1"
]

n_channels_half_roc = 37
n_channels_tileboards = 377 #It's not a mistake, there are 377 channels in 6 half-ROCs of the tileboard modules.

def import_jsons(mips_scale_json, tot_linearization_json, output_json):
  with open(mips_scale_json, "r") as f1:
    base_mips = json.load(f1)
  with open(tot_linearization_json, "r") as f2:
    base_tot = json.load(f2)
  with open(output_json, "r+") as f3:
    to_update = json.load(f3)
  return base_mips, base_tot, to_update

def modify_json(mips_scale_json, tot_linearization_json, output_json, do_mips_scale, do_tot_linearization):
  """
  Read the base JSONs and update the ouput one with the MIP scale and/or the TOT linearization parameters.
  """

  base_mips, base_tot, json_to_update = import_jsons(mips_scale_json, tot_linearization_json, output_json)

  #Convert MIP scale from the base JSON to the output JSON
  if do_mips_scale:
    for mod in mod_names:
      new_list = []
      #print(f"doing {mod}\n")
      #print(f"{base_json['layer_halfchips'][mod]['mpv']}\n")

      correction_index = 0
      for i in base_mips["layer_halfchips"][mod]["mpv"]:
        #print(f"doing {i} for {mod}\n")

        #Handle tileboard modules. Total of 377 channels in 6 half-ROCs
        correction_index += 1
        if mod == "TL_L44S1":
          correction_factor = i*1.3*0.9693
          if i < 0.0001:
            correction_factor = 1.0 

          if correction_index == 1:
            for j in range(36):
              new_list.append(1./correction_factor)
          if correction_index == 2:
            for j in range(36, 72):
              new_list.append(1./correction_factor) 
          if correction_index == 3:
            for j in range(72, 108):
              new_list.append(1./correction_factor)  
          if correction_index == 4:
            for j in range(108, 144):
              new_list.append(1./correction_factor)
          if correction_index == 5:
            for j in range(144, 180):
              new_list.append(1./correction_factor)   
          if correction_index == 6:
            for j in range(180, 216):
              new_list.append(1./correction_factor)
          continue
        #Handle Si modules
        for j in range(n_channels_half_roc):
          new_list.append(1./(i*5.15/3.54*0.9693))

      #Pad the list with 1.0 for the remaining channels in tileboard modules (to get to 377 channels, not all used)
      if mod == "TL_L44S1":
        for j in range(216, n_channels_tileboards):
          new_list.append(1.0)

      json_to_update[mod.replace('_','-')]['MIPS_scale'] = new_list

    write_mips_scale(output_json, json_to_update, [mod.replace('_','-') for mod in mod_names])

  #Copy TOT linearization parameters from the base TOT JSON to the output JSON
  if do_tot_linearization:
    for tot_param in ["TOTtoADC", "TOT_ped", "TOT_lin", "TOT_P0", "TOT_P1", "TOT_P2"]:
      for mod in mod_names:
        new_list = []
        for i in base_tot[mod.replace('_','-')][tot_param]:
          new_list.append(i)
          #print(f"doing {i} for {mod} and {tot_param}\n")
        json_to_update[mod.replace('_','-')][tot_param] = new_list

    write_tot_linearization(output_json, json_to_update, [mod.replace('_','-') for mod in mod_names])


def write_mips_scale(output_json, json_to_update, mods):
  """
  Replace only the "MIPS_scale" line of each module in mods.
  All the other lines of the output json stay as they are.
  """

  with open(output_json, "r") as f2:
    lines = f2.readlines()

  current_mod = None
  for k, line in enumerate(lines):
    m = re.match(r'^  "([^"]+)": \{', line)
    if m:
      current_mod = m.group(1)
    elif current_mod in mods and line.lstrip().startswith('"MIPS_scale":'):
      indent = line[:len(line) - len(line.lstrip())]
      comma = ',' if line.rstrip().endswith(',') else ''
      values = ', '.join(repr(v) for v in json_to_update[current_mod]['MIPS_scale'])
      lines[k] = f'{indent}"MIPS_scale": [ {values} ]{comma}\n'

  with open(output_json, "w") as f2:
    f2.writelines(lines)

def write_tot_linearization(output_json, json_to_update, mods):
  """
  Replace only the TOT linearization-related lines of each module in mods.
  All the other lines of the output json stay as they are.
  """

  with open(output_json, "r") as f2:
    lines = f2.readlines()

  current_mod = None

  for tot_param in ["TOTtoADC", "TOT_ped", "TOT_lin", "TOT_P0", "TOT_P1", "TOT_P2"]:
    for k, line in enumerate(lines):
      m = re.match(r'^  "([^"]+)": \{', line)
      if m:
        current_mod = m.group(1)
      elif current_mod in mods and line.lstrip().startswith(f'"{tot_param}":'):
        indent = line[:len(line) - len(line.lstrip())]
        comma = ',' if line.rstrip().endswith(',') else ''
        values = ', '.join(repr(v) for v in json_to_update[current_mod][f'{tot_param}'])
        lines[k] = f'{indent}"{tot_param}": [ {values} ]{comma}\n'
        #print(f"lines[k] = {lines[k]}\n")

    with open(output_json, "w") as f2:
      f2.writelines(lines)

if __name__=='__main__':

  from argparse import ArgumentParser
  parser = ArgumentParser(description="Apply MIP scale to JSON file")
  parser.add_argument('--input_mips', required=True, help='input mips scale file')
  parser.add_argument('--input_tot', required=True, help='input tot linearization file')
  parser.add_argument('--output', required=True, help='json file to update')
  parser.add_argument('--do_mips_scale', action='store_true', help='apply MIP scale')
  parser.add_argument('--do_tot_linearization', action='store_true', help='apply TOT linearization')
  args = parser.parse_args()

  modify_json(args.input_mips, args.input_tot, args.output, args.do_mips_scale, args.do_tot_linearization)

  extra_text = ""
  if args.do_mips_scale:
    extra_text += "-- MIP scale calibrations "
  if args.do_tot_linearization:
    extra_text += "-- TOT linearization "
    
  print(f"Calibration file {args.output} updated {extra_text}") 
