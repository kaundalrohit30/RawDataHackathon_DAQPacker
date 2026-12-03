CREATE TABLE IF NOT EXISTS `EraTable` (
    `ID` BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    `Era` VARCHAR(50) NOT NULL,
    `EraVersion` VARCHAR(50) NOT NULL,
    `OnlineEra` VARCHAR(50) NOT NULL,
    `Description` TINYTEXT, -- Intended for a brief description
    `Modules` MEDIUMTEXT NOT NULL,
    `SiCells` MEDIUMTEXT DEFAULT NULL,
    `SiPMCells` MEDIUMTEXT DEFAULT NULL,
    `Creation` TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (`ID`),
    UNIQUE KEY `uk_eratable_composite` (`Era`,`EraVersion`)
);

CREATE TABLE IF NOT EXISTS `OnlineConfig` (
    `ID` BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    `Run` INT DEFAULT 10000 NOT NULL,
    `Era` VARCHAR(50) NOT NULL,
    `IOVStart` INT DEFAULT 1 NOT NULL, 
    `IOVEnd` INT DEFAULT -1 NOT NULL, 
    `Type` ENUM('FEDConfig','ModConfig','TFEDConfig','TModConfig') NOT NULL,
    `Payload` JSON NOT NULL,
    PRIMARY KEY (`ID`),
    UNIQUE KEY `uk_onlineconfig_composite` (`Era`, `Run`, `Type`)
);

CREATE TABLE IF NOT EXISTS `RecoConfig` (
    `ID` BIGINT UNSIGNED NOT NULL AUTO_INCREMENT,
    `Run` INT DEFAULT 10000 NOT NULL,
    `Era` VARCHAR(50) NOT NULL,
    `IOVStart` INT DEFAULT 1 NOT NULL, 
    `IOVEnd` INT DEFAULT -1 NOT NULL, 
    `Type` ENUM('EnergyLoss','RecHitCalib') NOT NULL,
    `Payload` JSON NOT NULL,
    PRIMARY KEY (`ID`),
    UNIQUE KEY `uk_recoconfig_composite` (`Era`, `Run`, `Type`)
);