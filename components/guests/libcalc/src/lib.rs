#![no_std]

// A result travels in a u32: values stay below 2^31 and the top three report a failure.
pub const SYNTAX_ERROR: u32 = u32::MAX;
pub const DIVIDE_BY_ZERO: u32 = u32::MAX - 1;
pub const OUT_OF_RANGE: u32 = u32::MAX - 2;

/// Evaluate an integer expression with `+ - * / %` and parentheses, with the
/// precedence of the native calculator. Division truncates toward zero.
pub fn evaluate(expression: &[u8]) -> u32 {
    let mut parser = Parser {
        bytes: expression,
        position: 0,
    };
    let outcome = parser.expression().and_then(|value| {
        if parser.peek().is_none() {
            Ok(value)
        } else {
            Err(Fault::Syntax)
        }
    });
    match outcome {
        Ok(value) if (0..=0x7FFF_FFFF).contains(&value) => value as u32,
        Ok(_) => OUT_OF_RANGE,
        Err(Fault::DivisionByZero) => DIVIDE_BY_ZERO,
        Err(Fault::Syntax) => SYNTAX_ERROR,
    }
}

#[derive(Debug, PartialEq)]
enum Fault {
    Syntax,
    DivisionByZero,
}

type Result<T> = core::result::Result<T, Fault>;

struct Parser<'a> {
    bytes: &'a [u8],
    position: usize,
}

impl<'a> Parser<'a> {
    fn peek(&mut self) -> Option<u8> {
        while self.bytes.get(self.position) == Some(&b' ') {
            self.position += 1;
        }
        self.bytes.get(self.position).copied()
    }

    fn expression(&mut self) -> Result<i64> {
        let mut value = self.term()?;
        loop {
            match self.peek() {
                Some(b'+') => {
                    self.position += 1;
                    value = value.wrapping_add(self.term()?);
                }
                Some(b'-') => {
                    self.position += 1;
                    value = value.wrapping_sub(self.term()?);
                }
                _ => return Ok(value),
            }
        }
    }

    fn term(&mut self) -> Result<i64> {
        let mut value = self.factor()?;
        loop {
            match self.peek() {
                Some(b'*') => {
                    self.position += 1;
                    value = value.wrapping_mul(self.factor()?);
                }
                Some(op @ (b'/' | b'%')) => {
                    self.position += 1;
                    let divisor = self.factor()?;
                    if divisor == 0 {
                        return Err(Fault::DivisionByZero);
                    }
                    value = if op == b'/' {
                        value.wrapping_div(divisor)
                    } else {
                        value.wrapping_rem(divisor)
                    };
                }
                _ => return Ok(value),
            }
        }
    }

    fn factor(&mut self) -> Result<i64> {
        match self.peek() {
            Some(b'(') => {
                self.position += 1;
                let value = self.expression()?;
                if self.peek() == Some(b')') {
                    self.position += 1;
                    Ok(value)
                } else {
                    Err(Fault::Syntax)
                }
            }
            Some(digit @ b'0'..=b'9') => {
                let mut value = i64::from(digit - b'0');
                self.position += 1;
                while let Some(digit @ b'0'..=b'9') = self.bytes.get(self.position) {
                    value = value.wrapping_mul(10).wrapping_add(i64::from(digit - b'0'));
                    self.position += 1;
                }
                Ok(value)
            }
            _ => Err(Fault::Syntax),
        }
    }
}
