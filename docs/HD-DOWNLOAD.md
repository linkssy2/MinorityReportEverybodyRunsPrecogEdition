# Joining the HD texture pack

Download all three HD-Textures.zip.001 / .002 / .003 files from the same release into one folder. These are consecutive pieces of one ZIP, not three independent ZIP files. Keep their exact filenames.

Allow about 12 GB free while keeping the parts and assembled ZIP. After installation and successful verification, you can remove the downloaded parts and ZIP.

## Windows

Open Command Prompt in that download folder and run:

```bat
copy /b "Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip.001"+"Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip.002"+"Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip.003" "Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip"
```

## Linux / Steam Deck Desktop Mode

Open a terminal in the download folder and run:

```sh
cat "Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip.001" "Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip.002" "Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip.003" > "Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip"
```

Use an empty destination filename; these commands can replace an existing assembled ZIP.

## Verify and install

The joined ZIP is 6,052,120,235 bytes. SHA-256:

```text
1b583aa781f0356d637e57e35e3cd8d54df6b9f6f01c302a1c9276c17e0b2446
```

On Windows use `Get-FileHash "Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip" -Algorithm SHA256` in PowerShell. On Linux use `sha256sum "Minority-Report-Everybody-Runs-Precog-Edition-0.1.0-HD-Textures.zip"`.

With the game closed, Windows users select **Launcher > Options > Install HD Textures** and choose the joined ZIP. On Linux, extract the ZIP's `textures` folder into `GameData`, resulting in `GameData/textures/replacement`. Back up any existing replacement folder first. Restoration is incomplete; the pack is optional.
