// Native Rust shell over the very same engine.c as the firmware.
// This process owns one instrument. All calls are on the main thread.
use std::ffi::{c_char, CStr};
use std::io::{self, BufRead};

unsafe extern "C" {
    fn tt2_init();
    fn tt2_adc(input: u16, param: u16);
    fn tt2_edges(rising: u8, now: u32);
    fn tt2_key(key: u8, now: u32);
    fn tt2_tick(now: u32);
    fn tt2_dac(lane: u8) -> u16;
    fn tt2_tr() -> u8;
    fn tt2_line(row: u8, keyboard: u8, out: *mut c_char);
}

#[derive(Default)]
struct Panel {
    now: u32,
}

impl Panel {
    fn display(&self) {
        let mut line = [0; 22];
        // SAFETY: engine.h specifies 8 rows and NUL-terminated 22-byte buffers.
        unsafe {
            for row in 0..8 {
                tt2_line(row, 1, line.as_mut_ptr());
                println!("| {:21} |", CStr::from_ptr(line.as_ptr()).to_string_lossy());
            }
            let dac = [0, 1, 2, 3].map(|lane| tt2_dac(lane));
            println!(
                "{} ms   TR 4321 = {:04b}   DAC {dac:?}\n",
                self.now,
                tt2_tr()
            );
        }
    }

    fn command(&mut self, line: &str) -> Result<(), &'static str> {
        // SAFETY: only by-value arguments, no concurrent access to engine state.
        unsafe {
            if line.starts_with('(')
                && line.len() <= 56
                && line.bytes().all(|b| (32..127).contains(&b))
            {
                tt2_key(127, self.now); // Delete any failed edit.
                for key in line.bytes().chain([b'\n']) {
                    tt2_key(key, self.now);
                }
            } else if let Some(ms) = line.strip_prefix('+') {
                self.now = self
                    .now
                    .wrapping_add(ms.parse().map_err(|_| "use +milliseconds")?);
                tt2_tick(self.now);
            } else if line == "reset" {
                tt2_key(27, self.now);
            } else if let Some(values) = line.strip_prefix("adc ") {
                let pair: Vec<_> = values.split_whitespace().map(str::parse::<u16>).collect();
                match pair.as_slice() {
                    [Ok(a), Ok(b)] if *a < 4096 && *b < 4096 => tt2_adc(*a, *b),
                    _ => return Err("use adc IN PARAM with two values from 0 to 4095"),
                }
            } else if line.bytes().all(|c| (b'1'..=b'8').contains(&c)) {
                let mask = line.bytes().fold(0, |m, c| m | (1 << (c - b'1')));
                tt2_edges(mask, self.now);
            } else {
                return Err(
                    "use gates 1-8, +ms, reset, adc, a (lane ...) form up to 56 bytes, or quit",
                );
            }
        }
        Ok(())
    }
}

fn main() -> io::Result<()> {
    let mut panel = Panel::default();
    unsafe { tt2_init() };
    println!("tt2 | 1234 fires gates together, 5-8 reset lanes, +10 advances 10 ms");
    println!("Try (lane 1 500 param in), adc 1024 2048, reset, quit");
    panel.display();
    for line in io::stdin().lock().lines() {
        let line = line?;
        match line.trim() {
            "quit" => break,
            command => match panel.command(command) {
                Ok(()) => panel.display(),
                Err(error) => eprintln!("{error}"),
            },
        }
    }
    Ok(())
}
