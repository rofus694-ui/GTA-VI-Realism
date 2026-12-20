from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parent
output = root / "build" / "GTA-VI-Realism.zip"
with ZipFile(output, "w", ZIP_DEFLATED) as bundle:
    bundle.write(root / "build" / "RealismConfigurator.exe", "RealismConfigurator.exe")
    bundle.write(root / "README.md", "README.md")
    bundle.write(root / "build" / "Hero.png", "configurator.png")
    for item in sorted((root / "licenses").iterdir()):
        bundle.write(item, "licenses/" + item.name)
with ZipFile(output) as bundle:
    assert bundle.testzip() is None
print("Verified", output.name)
