// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The check-in rules, kept apart from the screen: a submitted form's
//! `(name, value)` pairs either make a `Guest` or a list of problems. The
//! engine does not validate (`required` and `min`/`max` describe the field;
//! they do not stop a submit), so the application decides.

/// The fields that can have a problem. `key()` is the id stem in page.xml:
/// `<key>-field` wraps the field, `<key>` is the control, `<key>-error` its
/// error line.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Field {
    Name,
    Email,
    Nights,
    Rules,
}

impl Field {
    pub const ALL: [Field; 4] = [Field::Name, Field::Email, Field::Nights, Field::Rules];

    pub fn key(self) -> &'static str {
        match self {
            Field::Name => "name",
            Field::Email => "email",
            Field::Nights => "nights",
            Field::Rules => "rules",
        }
    }

    pub fn label(self) -> &'static str {
        match self {
            Field::Name => "Full name",
            Field::Email => "Email",
            Field::Nights => "Nights",
            Field::Rules => "House rules",
        }
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Problem {
    pub field: Field,
    pub message: &'static str,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Guest {
    pub name: String,
    pub email: String,
    pub room: &'static str,
    pub nights: u32,
    pub breakfast: bool,
}

impl Guest {
    /// One line for the confirmation and the arrivals list.
    pub fn summary(&self) -> String {
        let nights = if self.nights == 1 { "night" } else { "nights" };
        let breakfast = if self.breakfast {
            "breakfast included"
        } else {
            "no breakfast"
        };
        format!(
            "{}: {}, {} {nights}, {breakfast}.",
            self.name, self.room, self.nights
        )
    }
}

/// The room a `<select name="room">` value stands for.
fn room_name(value: &str) -> &'static str {
    match value {
        "double" => "Double room",
        "suite" => "Harbour suite",
        _ => "Single room",
    }
}

/// Checks a submitted form. Checkboxes appear in `values` only when ticked.
pub fn validate(values: &[(String, String)]) -> Result<Guest, Vec<Problem>> {
    let get = |name: &str| {
        values
            .iter()
            .find(|(n, _)| n == name)
            .map(|(_, v)| v.trim())
    };
    let mut problems = Vec::new();
    let mut problem = |field, message| problems.push(Problem { field, message });

    let name = get("name").unwrap_or("");
    if name.is_empty() {
        problem(Field::Name, "Enter the guest's full name.");
    }
    let email = get("email").unwrap_or("");
    if email.is_empty() {
        problem(Field::Email, "Enter an email address for the bill.");
    } else if !looks_like_email(email) {
        problem(
            Field::Email,
            "An email address looks like name@example.com.",
        );
    }
    let nights = get("nights").and_then(|n| n.parse::<u32>().ok());
    let nights = match nights {
        Some(n) if (1..=14).contains(&n) => n,
        _ => {
            problem(Field::Nights, "Stays are 1 to 14 nights.");
            0
        }
    };
    if get("rules").is_none() {
        problem(Field::Rules, "The guest must accept the house rules.");
    }

    if !problems.is_empty() {
        return Err(problems);
    }
    Ok(Guest {
        name: name.to_string(),
        email: email.to_string(),
        room: room_name(get("room").unwrap_or("")),
        nights,
        breakfast: get("breakfast").is_some(),
    })
}

/// Something before one `@`, and a dot inside the part after it.
fn looks_like_email(text: &str) -> bool {
    match text.split_once('@') {
        Some((local, domain)) => {
            !local.is_empty() && !domain.contains('@') && domain.trim_matches('.').contains('.')
        }
        None => false,
    }
}
