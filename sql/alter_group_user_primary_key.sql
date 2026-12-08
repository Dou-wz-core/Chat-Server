ALTER TABLE `GroupUser`
    DROP PRIMARY KEY,
    ADD PRIMARY KEY (`groupid`, `userid`);
