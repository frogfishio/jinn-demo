// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! Stock count: how much is left on the shelves of a small café, item by item.
//!
//! `stock`, `page` and `screen` are the application, the same on iPhone and
//! on Android. `main.rs` is the part that belongs to the phone.

mod page;
pub mod screen;
mod stock;

pub type AppResult<T> = Result<T, Box<dyn std::error::Error>>;
