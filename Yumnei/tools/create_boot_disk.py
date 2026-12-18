#!/usr/bin/env python3
import argparse
import os
import pathlib
import shutil
import struct
import subprocess
import tempfile
import uuid

SECTOR_SIZE = 512
IMAGE_SIZE = 64 * 1024 * 1024
FIRST_PARTITION_LBA = 2048
PARTITION_TYPE_LINUX = 0x83


def run(*command: str) -> None:
    subprocess.run(command, check=True)


def write_mbr(image: pathlib.Path) -> None:
    total_sectors = IMAGE_SIZE // SECTOR_SIZE
    partition_sectors = total_sectors - FIRST_PARTITION_LBA
    with image.open("r+b") as output:
        mbr = bytearray(SECTOR_SIZE)
        mbr[446:462] = struct.pack(
            "<B3sB3sII",
            0x80,
            b"\x00\x02\x00",
            PARTITION_TYPE_LINUX,
            b"\xfe\xff\xff",
            FIRST_PARTITION_LBA,
            partition_sectors,
        )
        mbr[510:512] = b"\x55\xaa"
        output.write(mbr)


def resolve_mke2fs() -> list[str]:
    e2fsprogs = os.environ.get("E2FSPROGS") or shutil.which("e2fsprogs")
    if e2fsprogs:
        return [e2fsprogs, "--unpin-program=mke2fs"]
    mke2fs = shutil.which("mke2fs")
    if mke2fs:
        return [mke2fs]
    raise RuntimeError("mke2fs not found; set E2FSPROGS to the e2fsprogs executable")


def format_partition(image: pathlib.Path, root: pathlib.Path, filesystem_uuid: str) -> None:
    partition_blocks = (IMAGE_SIZE // SECTOR_SIZE - FIRST_PARTITION_LBA) // 2
    run(
        *resolve_mke2fs(),
        "-q",
        "-F",
        "-t",
        "ext2",
        "-b",
        "1024",
        "-U",
        filesystem_uuid,
        "-E",
        f"offset={FIRST_PARTITION_LBA * SECTOR_SIZE}",
        "-d",
        str(root),
        str(image),
        str(partition_blocks),
    )


def main() -> int:
    parser = argparse.ArgumentParser(description="Build a bootable Yumnei hard-drive image.")
    parser.add_argument("--overwrite", action="store_true", help="replace the generated output image")
    parser.add_argument("--data-only", action="store_true", help="create an ext2 root disk for an already-booted kernel (do not install BIOS GRUB)")
    parser.add_argument("--rootfs", type=pathlib.Path, help="copy this staged Yumnei root filesystem into the ext2 partition")
    parser.add_argument("output", type=pathlib.Path)
    parser.add_argument("kernel", type=pathlib.Path)
    parser.add_argument("grub_config", type=pathlib.Path)
    args = parser.parse_args()

    required_tools = ("grub-install",) if not args.data_only else ()
    missing = [tool for tool in required_tools if shutil.which(tool) is None]
    if missing:
        parser.error("missing required tools: " + ", ".join(missing))
    for path in (args.kernel, args.grub_config):
        if not path.is_file():
            parser.error(f"input file not found: {path}")
    if args.rootfs is not None and not args.rootfs.is_dir():
        parser.error(f"root filesystem directory not found: {args.rootfs}")
    if args.output.exists() and not args.overwrite:
        parser.error(f"refusing to overwrite existing image: {args.output}")

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as temp_dir:
        temp = pathlib.Path(temp_dir)
        image = temp / "disk.img"
        root = temp / "root"
        root.mkdir()
        if args.rootfs is not None:
            shutil.copytree(args.rootfs, root, dirs_exist_ok=True)
        boot = root / "boot"
        grub_dir = boot / "grub"
        grub_dir.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(args.kernel, boot / "krnl.elf")
        shutil.copyfile(args.grub_config, grub_dir / "grub.cfg")

        with image.open("wb") as output:
            output.truncate(IMAGE_SIZE)
        write_mbr(image)

        filesystem_uuid = str(uuid.uuid4())
        format_partition(image, root, filesystem_uuid)
        if not args.data_only:
            run(
                "grub-install",
                "--target=i386-pc",
                f"--boot-directory={boot}",
                "--modules=part_msdos ext2 multiboot2",
                "--recheck",
                "--skip-fs-probe",
                "--force",
                str(image),
            )
            # grub-install adds its modules and configuration to the staged /boot tree.
            format_partition(image, root, filesystem_uuid)
        os.replace(image, args.output)

    print(f"Created bootable disk image: {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
