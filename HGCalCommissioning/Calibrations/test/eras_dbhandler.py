import os
from typing import Optional, Union, Any
import mysql.connector as mysql
from mysql.connector import errorcode as sql_errorcode
from dotenv import dotenv_values
import questionary
import json
import rich
import argparse


class ErasDBHandler:
    """
    Helper class for interacting with the Eras database, providing methods to insert and update the era and configuration records.
    """

    def __init__(
        self,
        sqlenv: str,
        dbname: str = "Eras",
        dbschema: Union[None, str] = None,
        auto: bool = False,
        forceUpdate: bool = False,
        updateOnlyNew: bool = False,
    ):
        """
        `sqlenv` - the dotenv file with the url, port, user and pwd to use
        `dname` - the database to use
        `dbschema` - if given path to sql file with table_schemas it will attempt to create a database with this file
        `auto` - skips the prompt to the user on the actions to take if database is not present
        """

        self.dbname = dbname
        self.dbschema = dbschema
        self.dbtables = ["EraTable", "OnlineConfig", "RecoConfig"]
        self.auto = auto
        self.forceUpdate = forceUpdate
        self.updateOnlyNew = updateOnlyNew

        # configuration for the connection
        self.dbconfig = {
            "host": "dbod-cms-hgcal-dpg-runtable.cern.ch",
            "port": 5501,
            "user": "guest",
            "password": "",
        }
        if not sqlenv is None and os.path.isfile(sqlenv):
            self.dbconfig = dict(dotenv_values(sqlenv))  # type: ignore
        self.dbconfig.update({"database": self.dbname})

        self.testDBConnection()

    def testDBConnection(self):
        """tries to connect to the data base and recreate it if needed"""

        instantiate_db = False
        try:
            conn = mysql.connect(**self.dbconfig)
            conn.close()
        except mysql.Error as e:
            if e.errno == sql_errorcode.ER_BAD_DB_ERROR:
                # if database is not available and a config file for the tables was given try to create it
                print(f"Requested database does not yet exist")
                instantiate_db = (
                    True
                    if self.auto
                    else questionary.confirm(
                        f"Would you like to create {self.dbname}?",
                        default=True,
                    ).ask()
                )
            else:
                print(f"Failed to connect to database {self.dbname} with error:{e}")
                return

        # create DB
        if instantiate_db:
            config_nodb = dict(self.dbconfig)
            config_nodb.pop("database")
            conn = mysql.connect(**config_nodb)
            with conn.cursor() as cursor:
                cmd = f"CREATE DATABASE IF NOT EXISTS {self.dbname} CHARACTER SET utf8mb4 COLLATE utf8mb4_general_ci;"
                cursor.execute(cmd)
                print(f"Executing database creation command : {cmd}")
            conn.close()

        # connect again using directly the database
        conn = mysql.connect(**self.dbconfig)

        # check all tables exist
        with conn.cursor() as cursor:
            cmd = "SHOW TABLES"
            cursor.execute(cmd)
            available_tables = cursor.fetchall()

            create_tables = False
            missing_tables = not all([(t,) in available_tables for t in self.dbtables])
            if missing_tables:
                create_tables = (
                    True
                    if self.auto
                    else questionary.confirm(
                        f"Would you like to create the missing tables in DB",
                        default=True,
                    ).ask()
                )

            if create_tables:
                with open(self.dbschema, "r") as stream:
                    for cmd in stream.read().split(";"):
                        if not cmd.strip():
                            continue
                        cursor.execute(cmd.strip())
                print("Created tables in database")
                conn.commit()

        # all done here
        conn.close()
        print(f"{self.dbname} ready to be updated")

    def update_entry(
        self, table_name, values_dict, update_condition, update_condition_args, conn
    ):
        """wrapper to update already existing entry"""
        try:
            with conn.cursor() as cursor:
                for k, v in values_dict.items():
                    cmd_update_era = (
                        f"""UPDATE {table_name} SET {k}=%s WHERE {update_condition}"""
                    )
                    cmd_update_args = tuple([v] + update_condition_args)
                    cursor.execute(cmd_update_era, cmd_update_args)
                    conn.commit()

            print(
                f"Updated {table_name} where {update_condition} = {update_condition_args}"
            )
        except mysql.Error as update_err:
            conn.rollback()
            print(f"Error updating the existing entry: {update_err}")

    def insertNewEraFromDict(self, kwargs: dict):
        """takes care of inserting a new era in the database"""

        # Make a shallow copy to avoid mutating the input dict
        kwargs = kwargs.copy()

        if not "Era" in kwargs or not "Versions" in kwargs:
            print(f"Era/Versions is not specified to insert this {kwargs}")
            return

        # if existing, these are handled separately after creating the era
        # as they need to be linked to the same Era we make sure it is present in the dicts
        Era = kwargs.get("Era")
        for k in ["OnlineConfig", "RecoConfig"]:
            for i in range(len(kwargs.get(k, []))):
                kwargs[k][i]["Era"] = Era
        OnlineConfig = kwargs.pop("OnlineConfig", [])
        RecoConfig = kwargs.pop("RecoConfig", [])

        # read content of files if path is available and valid
        for v, version_dict in kwargs["Versions"].items():

            if not "Modules" in version_dict or not "OnlineEra" in version_dict:
                print(
                    f"OnlineEra/Modules is not specified for version {v} of era {Era}, skipping this version"
                )
                continue

            # assign versioned era
            version_dict["Era"] = kwargs["Era"]
            version_dict["EraVersion"] = v
            version_dict["Description"] = (
                (kwargs.get("Description") or "")
                + (version_dict.get("Description") or "")
                + f" (version {v})"
            )

            for k in ["Modules", "SiCells", "SiPMCells"]:
                if k in version_dict:
                    if os.path.isfile(version_dict[k]):
                        with open(version_dict[k], "r", encoding="utf-8") as f:
                            version_dict[k] = f.read()
                    else:
                        print(f"Removing {k} as file path is not valid")
                        version_dict.pop(k)

            # build the insert command
            keys_available = list(version_dict.keys())
            values_available = tuple(version_dict.values())
            n_keys = len(keys_available)
            cmd_insert_era = f"""INSERT INTO EraTable ( {','.join(keys_available)} )  VALUES ( {','.join(['%s'] * n_keys)} )"""

            # connect and run insert the command
            conn = mysql.connect(**self.dbconfig)
            try:
                with conn.cursor() as cursor:
                    cursor.execute(cmd_insert_era, values_available)
                    conn.commit()
                print(f"New era {version_dict['Era']} inserted successfully")
            except mysql.Error as err:
                if err.errno == 1062:
                    answer = (
                        "no"
                        if self.updateOnlyNew
                        else (
                            "yes"
                            if self.forceUpdate
                            else input(
                                f"Era '{version_dict['Era']}/{version_dict['EraVersion']} already exists. "
                                "Do you want to replace it? [y/N]: "
                            )
                            .strip()
                            .lower()
                        )
                    )
                    if answer in ("y", "yes"):
                        self.update_entry(
                            table_name="EraTable",
                            values_dict=version_dict,
                            update_condition="Era=%s AND EraVersion=%s",
                            update_condition_args=[
                                version_dict["Era"],
                                version_dict["EraVersion"],
                            ],
                            conn=conn,
                        )
                    else:
                        print(
                            f"Existing era {version_dict['Era']}/{version_dict['EraVersion']} was kept."
                        )
                else:
                    conn.rollback()
                    print(
                        f"Error inserting era {version_dict['Era']}/{version_dict['EraVersion']}: {err}"
                    )

            conn.close()

        # now deal with the online and reco configs : the function will take care of starting its own connection
        self.insertNewConfigsFromList(table="OnlineConfig", config_list=OnlineConfig)
        self.insertNewConfigsFromList(table="RecoConfig", config_list=RecoConfig)

    def insertNewConfigsFromList(self, table: str, config_list: list):
        """takes care of inserting the online/reco config in the database, given a list of dicts with the content and the name of the table to insert into"""
        for config_dict in config_list:
            self.insertNewConfigFromDict(table, config_dict)

    def insertNewConfig(
        self,
        table: str,
        Era: str,
        CfgType: str,
        Run: int = 10000,
        IOVStart: int = 1,
        IOVEnd: int = -1,
        Payload: Any = None,
    ):
        """wraps the procedure of inserting a new online/reco config in the database through a dict. table is used to select which table it should be uploaded to"""
        return self.insertNewConfigFromDict(
            table,
            {
                "Era": Era,
                "Type": CfgType,
                "Run": Run,
                "IOVStart": IOVStart,
                "IOVEnd": IOVEnd,
                "Payload": Payload,
            },
        )

    def insertNewConfigFromDict(self, table: str, kwargs: dict):
        """takes care of inserting a new online/reco config in the database using a dict. table is used to select which table it should be uploaded to"""

        # Make a shallow copy to avoid mutating the input dict
        kwargs = kwargs.copy()

        if "Era" not in kwargs or "Type" not in kwargs:
            print(f"Era/Type is not specified to insert in {table} this {kwargs}")
            return

        payload = kwargs.get("Payload", None)
        payload_str = ""
        if payload is None or not os.path.isfile(payload):
            print(f"Payload {payload} is not valid, skipping insert config")
            return
        try:
            with open(payload, "r") as stream:
                payload_str = json.dumps(json.load(stream))
                kwargs["Payload"] = payload_str

        except Exception as e:
            print(f"Payload {payload} is not valid, skipping insert config : {e}")
            return

        # build the insert command
        keys_available = list(kwargs.keys())
        values_available = tuple(kwargs.values())
        n_keys = len(keys_available)

        cmd_insert_config = f"""
        INSERT INTO {table} ( {','.join(keys_available)} ) 
        VALUES ( {','.join(['%s'] * n_keys)} )
        """

        # try to connect and run the command
        era, cfg_type = kwargs["Era"], kwargs["Type"]
        conn = mysql.connect(**self.dbconfig)
        try:
            with conn.cursor() as cursor:
                cursor.execute(cmd_insert_config, values_available)
                conn.commit()
            print(f"New {table} {cfg_type} for era {era} inserted successfully")

        except mysql.Error as err:
            if err.errno == 1062:
                answer = (
                    "no"
                    if self.updateOnlyNew
                    else (
                        "yes"
                        if self.forceUpdate
                        else input(
                            f"{table} {cfg_type} already exists for {era}"
                            "Do you want to replace it? [y/N]: "
                        )
                        .strip()
                        .lower()
                    )
                )
                if answer in ("y", "yes"):

                    self.update_entry(
                        table_name=table,
                        values_dict=kwargs,
                        update_condition=" AND ".join(
                            [f"{k}=%s" for k in kwargs if k != "Payload"]
                        ),
                        update_condition_args=[
                            v for k, v in kwargs.items() if k != "Payload"
                        ],
                        conn=conn,
                    )
                else:
                    print(f"Existing {cfg_type} payload for era {era} was kept.")
            else:
                conn.rollback()
                print(
                    f"Error inserting the new {cfg_type} payload for era {era} : {err}"
                )

        conn.close()

    def getO2OEraMap(
        self, cmd_select: str = "SELECT OnlineEra, Era, EraVersion FROM EraTable"
    ):
        """returns a dict with the mapping of era and online era"""

        o2o_dict: dict = {}
        try:
            conn = mysql.connect(**self.dbconfig)
            with conn.cursor() as cursor:
                cursor.execute(cmd_select)
                for row in cursor.fetchall():
                    online_era, offline_era, offline_era_version = row
                    o2o_dict[online_era] = f"{offline_era!r}/{offline_era_version!r}"
            conn.close()
        except mysql.Error as err:
            print(f"Error fetching the era map: {err}")

        return o2o_dict


def main():

    parser = argparse.ArgumentParser(
        prog="eras_dbhandler.py",
        description="handler for the Eras database",
        epilog="Developed for HGCAL commissioning",
    )
    parser.add_argument(
        "-e",
        "--env",
        default="data/mysql.env",
        help="use this file for the connection of the database (host, port, user, pwd)",
    )
    parser.add_argument(
        "--dbname", default="Eras_DBHandler_UnitTest", help="database name"
    )
    parser.add_argument(
        "--dbschema",
        default="test/eras_table.sql",
        help="create database tables for eras from this sql schema",
    )
    parser.add_argument(
        "--eras-json",
        help="json file with the eras configuration to insert in the DB",
        type=str,
        default=None,
    )
    parser.add_argument("--forceUpdate", action="store_true")
    parser.add_argument("--attemptUpdateAll", action="store_true")
    args = parser.parse_args()

    # init the handler
    db = ErasDBHandler(
        sqlenv=args.env,
        dbname=args.dbname,
        dbschema=args.dbschema,
        forceUpdate=args.forceUpdate,
        updateOnlyNew=not args.attemptUpdateAll,
    )

    # update
    if args.eras_json is not None and os.path.isfile(args.eras_json):
        with open(args.eras_json, "r") as f:
            era_config = json.load(f)
        for era_dict in era_config:
            db.insertNewEraFromDict(era_dict)

    # print the available O2O keys map
    o2o_map = db.getO2OEraMap()
    rich.print(f"[Online-to-offline era map]")
    rich.print(o2o_map)


if __name__ == "__main__":
    main()
