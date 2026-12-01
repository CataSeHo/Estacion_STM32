"""Copia el firmware e inserta las llamadas en los bloques USER CODE de CubeMX."""
import argparse
import re
import shutil
from pathlib import Path


def insert(source, section, code, *, at_beginning=False):
    if code.strip() in source:
        return source
    edge = "BEGIN" if at_beginning else "END"
    pattern = re.compile(r"(?m)^([ \t]*)(/\* USER CODE " + edge + " " +
                         re.escape(section) + r" \*/)[ \t]*$", re.IGNORECASE)

    def insertion(match):
        new_line = match[1] + code.strip()
        if at_beginning:
            return match[0] + "\n" + new_line
        return new_line + "\n" + match[0]

    source, count = pattern.subn(insertion, source)
    if count != 1:
        raise ValueError(f"Se esperaba un bloque USER CODE {section}")
    return source


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("proyecto", type=Path, help="Raíz del proyecto generado por CubeMX")
    root = cli.parse_args().proyecto
    fw = Path(__file__).resolve().parent
    main_c = root / "Core" / "Src" / "main.c"
    usb_c = root / "USB_DEVICE" / "App" / "usbd_cdc_if.c"
    try:
        main_text = main_c.read_text(encoding="utf-8")
        usb_text = usb_c.read_text(encoding="utf-8")
        main_text = insert(main_text, "Includes", '#include "station.h"')
        main_text = insert(main_text, "2", "Station_Init();")
        main_text = insert(main_text, "3", "Station_Task();", at_beginning=True)
        usb_section = re.search(r"/\* USER CODE END (INCLUDES?) \*/", usb_text, re.IGNORECASE)
        if not usb_section:
            raise ValueError("No se encontró el bloque INCLUDE o INCLUDES del USB CDC")
        usb_text = insert(usb_text, usb_section[1], '#include "station.h"')
        # Cube places the RX block end after return; insert before the re-arm.
        hook = "Station_UsbRx(Buf, *Len);"
        if hook not in usb_text:
            marker = "/* USER CODE BEGIN 6 */"
            if usb_text.count(marker) != 1:
                raise ValueError("No se encontró el bloque de recepción CDC 6")
            usb_text = usb_text.replace(marker, marker + "\n  " + hook)
    except (OSError, ValueError) as error:
        cli.exit(1, f"No se pudo preparar la integración: {error}\n")
    try:
        for extension, folder in (("c", "Src"), ("h", "Inc")):
            for source in sorted(fw.rglob(f"*.{extension}")):
                destination = root / "Core" / folder / source.relative_to(fw)
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source, destination)
        main_c.write_text(main_text, encoding="utf-8")
        usb_c.write_text(usb_text, encoding="utf-8")
    except OSError as error:
        cli.exit(1, f"No se pudo escribir el firmware: {error}\n")
    print("Firmware integrado. Actualiza el proyecto en CubeIDE y compila.")


if __name__ == "__main__":
    main()
