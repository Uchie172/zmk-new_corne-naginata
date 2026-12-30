using var port = new FileStream(args[0],FileMode.Open,FileAccess.ReadWrite,FileShare.ReadWrite,1);
try { Studio.Sync(port); return 0; }
catch (InvalidDataException) { return 2; }
