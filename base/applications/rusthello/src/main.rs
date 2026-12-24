/*
 * PROJECT:     LiberNT Rust prototype
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Checks that a Rust std program runs on LiberNT
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

use std::fs;
use std::io::Write;
use std::thread;

#[repr(C)]
struct OsVersionInfoW {
    size: u32,
    major: u32,
    minor: u32,
    build: u32,
    platform: u32,
    csd_version: [u16; 128],
}

#[link(name = "ntdll")]
extern "system" {
    fn RtlGetVersion(info: *mut OsVersionInfoW) -> i32;
}

fn main() {
    let mut info = OsVersionInfoW {
        size: std::mem::size_of::<OsVersionInfoW>() as u32,
        major: 0,
        minor: 0,
        build: 0,
        platform: 0,
        csd_version: [0; 128],
    };
    let status = unsafe { RtlGetVersion(&mut info) };

    let sum: u64 = (0..4u64)
        .map(|t| thread::spawn(move || (t * 1000..(t + 1) * 1000).sum::<u64>()))
        .collect::<Vec<_>>()
        .into_iter()
        .map(|h| h.join().unwrap())
        .sum();

    let path = std::env::temp_dir().join("rusthello.txt");
    let file_ok = fs::write(&path, "rust")
        .and_then(|_| fs::read_to_string(&path))
        .map(|s| s == "rust")
        .unwrap_or(false);
    let _ = fs::remove_file(&path);

    let report = format!(
        "RUSTHELLO status={:#x} version={}.{}.{} threads={} file={}",
        status,
        info.major,
        info.minor,
        info.build,
        sum == 7_998_000,
        file_ok
    );

    println!("{report}");
    if let Ok(mut port) = fs::OpenOptions::new().write(true).open(r"\\.\COM1") {
        let _ = write!(port, "\r\n{report}\r\n");
    }
}
