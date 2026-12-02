import pandas as pd  # type: ignore
import sys
import rich
import re


def getSimplifiedModuleLocatorDict(url):

    df = pd.read_csv(url, sep="\\s+")
    df = df.sort_values(by=["fedid", "captureblock", "econdidx"])

    fed_dict = {}
    for fedid, group in df.groupby("fedid"):

        offset = 0
        fed_dict[fedid] = []
        for cb, cbgroup in group.groupby("captureblock"):
            typecodes = cbgroup["typecode"].values.tolist()
            fed_dict[fedid].append(
                {cb: [[i + offset, t] for i, t in enumerate(typecodes)]}
            )
            offset += cbgroup.shape[0]

    return fed_dict


def parseRawDump(url):

    values = []
    with open(url, "r") as stream:
        for line in stream:
            parts = line.split()
            if len(parts) != 2:
                continue
            if len(parts[1]) != 16:
                continue
            lsb32 = int(parts[1][0:8], 16)
            msb32 = int(parts[1][8:], 16)
            values += [msb32, lsb32]

    # read event identifier
    fedid = values[0]
    slink_header_msb = (values[3] << 32) | values[2]
    event_id = slink_header_msb & 0xFFFFFFFFFFF
    orbit_id = values[-3]
    bx_id = values[-2] & 0xFFF
    rich.print(f'Event : {event_id}  Orbit : {orbit_id}  BX : {bx_id}')
    
    # expected capture block
    cb_header = (
        (0x7F << 57)
        | (bx_id << 45)
        | (((event_id % 2**6) & 0x3F) << 39)
        | ((orbit_id % 2**3) & 0x7) << 36
    )
    cb_header_mask = (2**28 - 1) << 36

    # expected ECON-D
    econd_header = (
        (0x154 << 55)
        | (bx_id << 20)
        | (((event_id % 2**6) & 0x3F) << 14)
        | (((orbit_id % 2**3) & 0x7) << 11)
    )
    econd_mask = (0x1FF << 55) | ((2**21 - 1) << 11)

    cbvalues = []
    global_econd_status = []
    econd_payload = []
    for x, y in zip(values[:-1], values[1:]):

        w64 = (y << 32) | x

        if (w64 & cb_header_mask) == cb_header:
            econdstatus = [((w64 >> i * 3) & 0x7) for i in range(12)]
            cbvalues.append([f"0x{w64:x}", econdstatus])
            for status in econdstatus:
                if status == 7:
                    continue
                global_econd_status.append([status, None, 0])

        if (w64 & econd_mask) == econd_header:
            payload = (w64 >> 46) & 0x1FF
            econd_payload.append([f"0x{w64:x}", payload])

    inormal = 0
    for i, status in enumerate(global_econd_status):
        if status[0] != 0:
            continue
        global_econd_status[i][1] = econd_payload[inormal][0]
        global_econd_status[i][2] = econd_payload[inormal][1]
        inormal += 1

    return fedid, cbvalues, global_econd_status


def toMarkdown(data, columns=[], index=False):
    df = pd.DataFrame(data, columns=columns)
    rich.print(df.to_markdown(index=index))
    del df


def main():

    modlocator = sys.argv[1]
    all_fed_dict = getSimplifiedModuleLocatorDict(modlocator)

    rawdump = sys.argv[2]
    fedid, cbvalues, global_econd_status = parseRawDump(rawdump)

    print(f"Analysing data for FED={fedid}")

    # check if FED is expected in module locator
    fed_dict = all_fed_dict.get(fedid, None)
    if fed_dict is None:
        rich.print(
            f"FED is not expected in module locator, values expected are {all_fed_dict.keys()}...stopping comparison here"
        )
        return

    # check if capture blocks are consistent with expectation
    ncb_expected = len(fed_dict)
    ncb_parsed = len(cbvalues)
    rich.print("\n")
    toMarkdown(cbvalues, columns=["CB header", "ECON status"], index=True)
    if ncb_expected != ncb_parsed:
        rich.print(
            f"Expected {ncb_expected} but parsed {ncb_parsed} capture blocks...stopping comparison here"
        )
        return

    # check if ECONs are consistent with expectation
    necons_expected = 0
    for cb_desc in fed_dict:
        for cb, econs in cb_desc.items():
            necons_expected += len(econs)
    necons_parsed = len(global_econd_status)
    rich.print("\n")
    toMarkdown(
        global_econd_status, columns=["Status", "ECON-D header", "Payload"], index=True
    )
    if necons_expected != necons_parsed:
        rich.print(
            f"Expected {necons_expected} but parsed {necons_parsed} ECONs for FED={fedid}...stopping comparison here"
        )
        return

    rich.print(
        f"\nCounted {ncb_expected} capture blocks and {necons_expected} ECONs consistent with expectations"
    )

    # join all info in a single table
    rich.print(f"\nOverview summary\n")
    data = []
    for icb, cbdesc in enumerate(fed_dict):
        cbheader, statusbits = cbvalues[icb]
        for cb, econs in cbdesc.items():
            for iecon, typecode in econs:
                status, econdheader, payload = global_econd_status[iecon]
                data.append(
                    [
                        typecode,
                        iecon,
                        f"0b{status:03b}",
                        payload,
                        econdheader,
                        icb,
                        cb,
                        cbheader,
                    ]
                )
    toMarkdown(
        data,
        columns=[
            "Typecode",
            "ECON-D idx",
            "Status",
            "Payload",
            "Header",
            "CB index",
            "CB",
            "CB header",
        ],
    )


if __name__ == "__main__":
    main()
