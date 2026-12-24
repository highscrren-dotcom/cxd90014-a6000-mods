#!/usr/bin/env python3
"""Copy Soviet Lens Assistant shot log into ARW and JPG EXIF."""

import argparse
import csv
import io
import math
import subprocess
import sys
from datetime import datetime
from pathlib import Path

LEAD_SECONDS = 2.0
SLACK_SECONDS = 8.0
TIME_FORMAT = "%Y:%m:%d %H:%M:%S"
IMAGE_SUFFIXES = {".arw", ".jpg", ".jpeg"}


def parse_log(text):
    shots = []
    for row in csv.reader(io.StringIO(text)):
        if not row or not row[0].strip() or row[0] == "DateTime" or row[0].startswith("#"):
            continue
        if len(row) < 5:
            continue
        try:
            shot_time = datetime.strptime(row[0].strip(), TIME_FORMAT)
            float(row[2])
            int(row[3])
            float(row[4])
        except ValueError:
            continue
        shots.append({
            "time": shot_time,
            "model": row[1].strip(),
            "focal": row[2].strip(),
            "focal35": row[3].strip(),
            "fnumber": row[4].strip(),
        })
    shots.sort(key=lambda shot: shot["time"])
    return shots


def match_shot(shots, image_time, lead=LEAD_SECONDS, slack=SLACK_SECONDS):
    best = None
    for shot in shots:
        delta = (image_time - shot["time"]).total_seconds()
        if -lead <= delta <= slack and (best is None or shot["time"] >= best["time"]):
            best = shot
    return best


def apex_aperture(fnumber):
    return "%.4f" % (2.0 * math.log(float(fnumber), 2.0))


def exiftool_write_args(path, shot):
    return [
        "exiftool",
        "-overwrite_original",
        "-LensModel=%s" % shot["model"],
        "-Lens=%s" % shot["model"],
        "-FocalLength=%s" % shot["focal"],
        "-FocalLengthIn35mmFormat=%s" % shot["focal35"],
        "-FNumber=%s" % shot["fnumber"],
        "-ApertureValue=%s" % apex_aperture(shot["fnumber"]),
        str(path),
    ]


def locate(card):
    root = Path(card)
    log_here = root / "SOVIET_LENS.csv"
    if log_here.is_file():
        return log_here, root
    parent_log = root.parent / "SOVIET_LENS.csv"
    if root.name.upper() == "DCIM" and parent_log.is_file():
        return parent_log, root.parent
    return log_here, root


def image_files(root):
    dcim = root / "DCIM"
    base = dcim if dcim.is_dir() else root
    found = []
    for path in base.rglob("*"):
        if path.is_file() and path.suffix.lower() in IMAGE_SUFFIXES:
            found.append(path)
    found.sort()
    return found


def read_datetime(path, runner):
    result = runner(
        ["exiftool", "-s3", "-DateTimeOriginal", str(path)],
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        raise RuntimeError(result.stderr.strip() or "exiftool failed on %s" % path.name)
    return result.stdout.strip()


def plan_jobs(shots, images):
    jobs = []
    skipped = []
    for path, stamp in images:
        if not stamp:
            skipped.append(path)
            continue
        try:
            image_time = datetime.strptime(stamp.strip(), TIME_FORMAT)
        except ValueError:
            skipped.append(path)
            continue
        shot = match_shot(shots, image_time)
        if shot is None:
            skipped.append(path)
        else:
            jobs.append((path, shot))
    return jobs, skipped


def archive_log(log_path, moment=None):
    moment = moment or datetime.now()
    target = log_path.with_name("SOVIET_LENS_%s.bak" % moment.strftime("%Y%m%d_%H%M%S"))
    if target.exists():
        target = log_path.with_name("SOVIET_LENS_%s_%d.bak" % (moment.strftime("%Y%m%d_%H%M%S"), moment.microsecond))
    log_path.rename(target)
    return target


def main(argv):
    parser = argparse.ArgumentParser(description="Проставить объектив из SOVIET_LENS.csv в ARW и JPG.")
    parser.add_argument("card", help="корень флешки или папка DCIM")
    parser.add_argument("--dry-run", action="store_true", help="показать соответствия и не записывать файлы")
    parser.add_argument("--archive", action="store_true", help="после успешной записи переименовать лог в SOVIET_LENS_*.bak")
    args = parser.parse_args(argv)
    log_path, root = locate(args.card)
    if not log_path.is_file():
        print("Лог не найден: %s" % log_path)
        return 1
    shots = parse_log(log_path.read_text(encoding="utf-8"))
    if not shots:
        print("В логе нет кадров: %s" % log_path)
        return 1
    images = []
    for path in image_files(root):
        images.append((path, read_datetime(path, subprocess.run)))
    jobs, skipped = plan_jobs(shots, images)
    for path in skipped:
        print("пропуск %s" % path.name)
    if not jobs:
        print("Совпадений нет.")
        return 0
    for path, shot in jobs:
        print("%s -> %s f/%s" % (path.name, shot["model"], shot["fnumber"]))
        if args.dry_run:
            continue
        result = subprocess.run(exiftool_write_args(path, shot))
        if result.returncode != 0:
            print("exiftool не записал %s" % path.name, file=sys.stderr)
            return result.returncode
    print("Готово: %d файл(ов)." % len(jobs))
    if args.archive and not args.dry_run:
        archived = archive_log(log_path)
        print("Лог убран в %s" % archived.name)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
