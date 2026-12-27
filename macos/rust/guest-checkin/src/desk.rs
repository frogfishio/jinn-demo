// SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft
// SPDX-License-Identifier: MIT

//! The front desk screen: it turns the events of each batch of input into
//! one patch. Submitting runs the rules in `form.rs`; problems mark their
//! fields and fill the summary at the top; a good form checks the guest in
//! and resets itself for the next arrival.

use jinn::{EventKind, FocusOptions, Ids, NodeId, Patch};

use crate::form::{validate, Field, Guest, Problem};
use crate::screen::{AppResult, Screen};

/// One field's nodes: the wrapper that carries `field--error`, the control,
/// and the error line with the text node this program put in it.
struct FieldNodes {
    wrapper: NodeId,
    wrapper_class: String,
    control: NodeId,
    error: NodeId,
    error_text: NodeId,
    /// Whether the error line is showing (the document has no `hidden`).
    shown: bool,
}

/// A choice control whose state the program mirrors into the document, so
/// the document says what the user sees and can be reset by a patch.
struct Choices {
    breakfast: NodeId,
    rules: NodeId,
    room: NodeId,
    /// Each room option, by its value.
    room_options: Vec<(String, NodeId)>,
    ticked: Vec<NodeId>,
    room_value: String,
}

pub struct FrontDesk {
    pub guests: Vec<Guest>,
    pub problems: Vec<Problem>,
    fields: Vec<(Field, FieldNodes)>,
    choices: Choices,
    form: NodeId,
    name: NodeId,
    email: NodeId,
    nights: NodeId,
    problems_box: NodeId,
    problem_list: NodeId,
    /// The summary's rows: list item, its button, the field it leads to.
    problem_rows: Vec<(NodeId, NodeId, Field)>,
    done_box: NodeId,
    done_text: NodeId,
    arrivals_text: NodeId,
    guest_list: NodeId,
    problems_shown: bool,
    done_shown: bool,
}

impl FrontDesk {
    pub fn attach(screen: &mut Screen) -> AppResult<Self> {
        let mut patch = Patch::new();
        let mut fields = Vec::new();
        for field in Field::ALL {
            let key = field.key();
            let error = screen.node(&format!("{key}-error"))?;
            let error_text = screen.ids.next_id();
            patch.create_text(error_text, "").append(error, error_text);
            let wrapper = screen.node(&format!("{key}-field"))?;
            let wrapper_class = attribute(&screen.doc.node_json(wrapper)?, "class");
            fields.push((
                field,
                FieldNodes {
                    wrapper,
                    wrapper_class,
                    control: screen.node(key)?,
                    error,
                    error_text,
                    shown: false,
                },
            ));
        }
        let (done_text, arrivals_text) = (screen.ids.next_id(), screen.ids.next_id());
        patch
            .create_text(done_text, "")
            .append(screen.node("done-text")?, done_text)
            .create_text(arrivals_text, "0 checked in")
            .append(screen.node("arrivals")?, arrivals_text);
        let choices = Choices {
            breakfast: screen.node("breakfast")?,
            rules: screen.node("rules")?,
            room: screen.node("room")?,
            room_options: room_options(screen)?,
            ticked: Vec::new(),
            room_value: "single".to_string(),
        };
        let desk = FrontDesk {
            guests: Vec::new(),
            problems: Vec::new(),
            fields,
            choices,
            form: screen.node("checkin")?,
            name: screen.node("name")?,
            email: screen.node("email")?,
            nights: screen.node("nights")?,
            problems_box: screen.node("problems")?,
            problem_list: screen.node("problem-list")?,
            problem_rows: Vec::new(),
            done_box: screen.node("done")?,
            done_text,
            arrivals_text,
            guest_list: screen.node("guests")?,
            problems_shown: false,
            done_shown: false,
        };
        screen.apply(&patch)?;
        screen.render()?;
        Ok(desk)
    }

    /// Drains the events of the last input and answers them with one patch.
    pub fn handle(&mut self, screen: &mut Screen) -> AppResult<()> {
        let mut patch = Patch::new();
        let mut focus = None;
        for event in screen.events()? {
            let target = event.target;
            match event.kind {
                EventKind::Submit { values } if target == self.form => match validate(&values) {
                    Ok(guest) => self.check_in(&mut patch, &mut screen.ids, guest),
                    Err(problems) => {
                        self.problems = problems;
                        self.show_done(&mut patch, None);
                    }
                },
                EventKind::Input { value } => {
                    self.mirror_choice(&mut patch, target, &value);
                    // Editing a field that has a problem clears the problem;
                    // the rules run again on the next submit.
                    if let Some(field) = self.field_of(target) {
                        self.problems.retain(|p| p.field != field);
                    }
                }
                // A row of the summary asks to go to its field.
                EventKind::Activate => {
                    if let Some(&(_, _, field)) =
                        self.problem_rows.iter().find(|(_, b, _)| *b == target)
                    {
                        focus = self.control_of(field);
                    }
                }
                _ => {}
            }
        }
        self.show_problems(&mut patch, &mut screen.ids);
        screen.apply(&patch)?;
        screen.render()?;
        // Focus is moved in the document as last rendered.
        if let Some(control) = focus {
            let visible = FocusOptions {
                visible: true,
                ..FocusOptions::default()
            };
            screen
                .renderer
                .request_focus(&screen.doc, Some(control), visible)?;
            screen.render()?;
        }
        Ok(())
    }

    /// The summary's button for `field`'s problem, while it is listed.
    pub fn problem_button(&self, field: Field) -> Option<NodeId> {
        self.problem_rows
            .iter()
            .find(|(_, _, f)| *f == field)
            .map(|(_, button, _)| *button)
    }

    fn field_of(&self, control: NodeId) -> Option<Field> {
        self.fields
            .iter()
            .find(|(_, nodes)| nodes.control == control)
            .map(|(field, _)| *field)
    }

    fn control_of(&self, field: Field) -> Option<NodeId> {
        self.fields
            .iter()
            .find(|(f, _)| *f == field)
            .map(|(_, nodes)| nodes.control)
    }

    /// Records a ticked box or a chosen room in the document.
    fn mirror_choice(&mut self, patch: &mut Patch, target: NodeId, value: &str) {
        let c = &mut self.choices;
        if target == c.breakfast || target == c.rules {
            let ticked = value == "true";
            if ticked && !c.ticked.contains(&target) {
                patch.set_attribute(target, "checked", "");
                c.ticked.push(target);
            } else if !ticked && c.ticked.contains(&target) {
                patch.remove_attribute(target, "checked");
                c.ticked.retain(|&n| n != target);
            }
        } else if target == c.room {
            select_room(patch, c, value);
        }
    }

    fn check_in(&mut self, patch: &mut Patch, ids: &mut Ids, guest: Guest) {
        self.problems.clear();
        self.show_done(patch, Some(&guest.summary()));
        let (row, text) = (ids.next_id(), ids.next_id());
        patch
            .create_element(row, "li")
            .set_attribute(row, "class", "guest")
            .create_text(text, &guest.summary())
            .append(row, text)
            .append(self.guest_list, row);
        self.guests.push(guest);
        patch.set_text(
            self.arrivals_text,
            &format!("{} checked in", self.guests.len()),
        );

        // Ready for the next arrival. Writing `value` makes a text control
        // take the document's value again; the choices go back to their
        // defaults through the attributes they are mirrored in.
        patch
            .set_attribute(self.name, "value", "")
            .set_attribute(self.email, "value", "")
            .set_attribute(self.nights, "value", "1");
        for ticked in std::mem::take(&mut self.choices.ticked) {
            patch.remove_attribute(ticked, "checked");
        }
        select_room(patch, &mut self.choices, "single");
    }

    fn show_done(&mut self, patch: &mut Patch, text: Option<&str>) {
        match text {
            Some(text) => {
                patch.set_text(self.done_text, text);
                if !self.done_shown {
                    patch.remove_attribute(self.done_box, "hidden");
                }
            }
            None if self.done_shown => {
                patch.set_attribute(self.done_box, "hidden", "");
            }
            None => {}
        }
        self.done_shown = text.is_some();
    }

    /// Makes the page show `self.problems`: each field's error line and
    /// class, and one summary row per problem (rebuilt with fresh ids).
    fn show_problems(&mut self, patch: &mut Patch, ids: &mut Ids) {
        for (field, nodes) in &mut self.fields {
            let problem = self.problems.iter().find(|p| p.field == *field);
            match (problem, nodes.shown) {
                (Some(problem), shown) => {
                    patch
                        .set_text(nodes.error_text, problem.message)
                        .set_attribute(
                            nodes.wrapper,
                            "class",
                            &format!("{} field--error", nodes.wrapper_class),
                        )
                        .set_attribute(nodes.control, "aria-invalid", "true");
                    if !shown {
                        patch.remove_attribute(nodes.error, "hidden");
                    }
                    nodes.shown = true;
                }
                (None, true) => {
                    patch
                        .set_attribute(nodes.error, "hidden", "")
                        .set_attribute(nodes.wrapper, "class", &nodes.wrapper_class)
                        .remove_attribute(nodes.control, "aria-invalid");
                    nodes.shown = false;
                }
                (None, false) => {}
            }
        }

        for (row, _, _) in self.problem_rows.drain(..) {
            patch.remove(row);
        }
        for problem in &self.problems {
            let (row, button, label, text) =
                (ids.next_id(), ids.next_id(), ids.next_id(), ids.next_id());
            patch
                .create_element(row, "li")
                .set_attribute(row, "class", "validation-summary__issue")
                .create_element(button, "button")
                .set_attribute(button, "type", "button")
                .set_attribute(button, "class", "btn btn--plain validation-summary__link")
                .create_element(label, "strong")
                .create_text(text, &format!("{}: ", problem.field.label()))
                .append(label, text)
                .append(button, label);
            let message = ids.next_id();
            patch
                .create_text(message, problem.message)
                .append(button, message)
                .append(row, button)
                .append(self.problem_list, row);
            self.problem_rows.push((row, button, problem.field));
        }

        let show = !self.problems.is_empty();
        if show && !self.problems_shown {
            patch.remove_attribute(self.problems_box, "hidden");
        } else if !show && self.problems_shown {
            patch.set_attribute(self.problems_box, "hidden", "");
        }
        self.problems_shown = show;
    }
}

/// Moves `selected` to the option with `value`.
fn select_room(patch: &mut Patch, choices: &mut Choices, value: &str) {
    if choices.room_value == value {
        return;
    }
    for (option_value, option) in &choices.room_options {
        if *option_value == choices.room_value {
            patch.remove_attribute(*option, "selected");
        }
        if option_value == value {
            patch.set_attribute(*option, "selected", "");
        }
    }
    choices.room_value = value.to_string();
}

/// The room options as `(value, node)`; page.xml gives each `id="room-<value>"`.
fn room_options(screen: &Screen) -> AppResult<Vec<(String, NodeId)>> {
    ["single", "double", "suite"]
        .into_iter()
        .map(|value| Ok((value.to_string(), screen.node(&format!("room-{value}"))?)))
        .collect()
}

/// The value of attribute `name` in a node's JSON (`["name","value"]`).
fn attribute(json: &str, name: &str) -> String {
    let key = format!("[\"{name}\",\"");
    json.find(&key)
        .map(|start| &json[start + key.len()..])
        .and_then(|rest| rest.split('"').next())
        .unwrap_or("")
        .to_string()
}
