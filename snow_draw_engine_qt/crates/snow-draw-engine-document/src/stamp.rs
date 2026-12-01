use serde::{Deserialize, Serialize};
use snow_draw_engine_core::{ColorRgba8, DrawRect, ErrorCode, Point};

/// Pixels for an image are kept by the host. The immutable key identifies
/// the exact PNG used by a placed stamp, including after a preset is edited.
#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub enum StampContent {
    Text {
        text: String,
        font_family: String,
        color: ColorRgba8,
    },
    Image {
        image_key: String,
        aspect_ratio: f64,
    },
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct StampAppearance {
    pub content: StampContent,
    pub border_color: Option<ColorRgba8>,
}

impl StampAppearance {
    pub fn image_key(&self) -> Option<&str> {
        match &self.content {
            StampContent::Image { image_key, .. } => Some(image_key),
            StampContent::Text { .. } => None,
        }
    }

    fn validate(&self) -> Result<(), ErrorCode> {
        let valid = match &self.content {
            StampContent::Text {
                text, font_family, ..
            } => !text.trim().is_empty() && text.len() <= 1024 && font_family.len() <= 512,
            StampContent::Image {
                image_key,
                aspect_ratio,
            } => {
                image_key.len() == 64
                    && image_key.bytes().all(|byte| byte.is_ascii_hexdigit())
                    && aspect_ratio.is_finite()
                    && *aspect_ratio > 0.0
            }
        };
        if !valid {
            return Err(ErrorCode::InvalidArgument);
        }
        Ok(())
    }
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct StampData {
    pub center: Point<f64>,
    pub width: f64,
    pub height: f64,
    pub rotation: f64,
    pub opacity: f64,
    pub appearance: StampAppearance,
}

impl StampData {
    pub fn rect_proxy(&self) -> crate::RectangleData {
        crate::RectangleData {
            text_element_id: None,
            rectangle_kind: crate::RectangleElementKind::Rectangle,
            highlight_shape: crate::HighlightShape::Rectangle,
            center: self.center,
            width: self.width,
            height: self.height,
            rotation: self.rotation,
            opacity: self.opacity,
            fill: ColorRgba8::default(),
            fill_style: Default::default(),
            stroke: ColorRgba8::default(),
            stroke_width: 0.0,
            stroke_style: Default::default(),
            stroke_rendering_style: Default::default(),
            stroke_rendering_seed: 0,
            corner_radii: Default::default(),
        }
    }

    pub fn with_rect(&self, rect: crate::RectangleData) -> Self {
        Self {
            center: rect.center,
            width: rect.width,
            height: rect.height,
            rotation: rect.rotation,
            opacity: rect.opacity,
            appearance: self.appearance.clone(),
        }
    }

    pub fn translated(&self, offset: Point<f64>) -> Self {
        Self {
            center: Point::new(self.center.x + offset.x, self.center.y + offset.y),
            ..self.clone()
        }
    }

    pub fn paint_bounds(&self) -> DrawRect {
        let (sin, cos) = self.rotation.sin_cos();
        let half_width = (self.width * cos.abs() + self.height * sin.abs()) / 2.0;
        let half_height = (self.width * sin.abs() + self.height * cos.abs()) / 2.0;
        DrawRect::new(
            self.center.x - half_width,
            self.center.y - half_height,
            self.center.x + half_width,
            self.center.y + half_height,
        )
    }

    pub fn hit_test(&self, point: Point<f64>, tolerance: f64) -> bool {
        let (sin, cos) = self.rotation.sin_cos();
        let x = point.x - self.center.x;
        let y = point.y - self.center.y;
        (x * cos + y * sin).abs() <= self.width / 2.0 + tolerance
            && (y * cos - x * sin).abs() <= self.height / 2.0 + tolerance
    }
}

pub fn validate_stamp(stamp: &StampData) -> Result<(), ErrorCode> {
    stamp.appearance.validate()?;
    if !stamp.center.x.is_finite()
        || !stamp.center.y.is_finite()
        || !stamp.rotation.is_finite()
        || !stamp.width.is_finite()
        || stamp.width <= 0.0
        || !stamp.height.is_finite()
        || stamp.height <= 0.0
        || !(0.0..=1.0).contains(&stamp.opacity)
    {
        return Err(ErrorCode::InvalidArgument);
    }
    Ok(())
}

/// A document-wide tiled decoration. Disabled layers are represented by None,
/// so removed stamps have no effect on content checks or exports.
#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct StampWatermarkConfig {
    pub appearance: StampAppearance,
    pub size: f64,
    pub opacity: f64,
    pub angle: f64,
    pub gap: f64,
}

impl StampWatermarkConfig {
    pub fn validate(&self) -> Result<(), ErrorCode> {
        self.appearance.validate()?;
        if !(16.0..=600.0).contains(&self.size)
            || !(0.0..=1.0).contains(&self.opacity)
            || !(-180.0..=180.0).contains(&self.angle)
            || !(10.0..=400.0).contains(&self.gap)
        {
            return Err(ErrorCode::InvalidArgument);
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{Document, ElementMeta, Transaction, WatermarkConfig};

    fn appearance() -> StampAppearance {
        StampAppearance {
            content: StampContent::Text {
                text: "Review".into(),
                font_family: String::new(),
                color: ColorRgba8 {
                    r: 200,
                    g: 0,
                    b: 0,
                    a: 255,
                },
            },
            border_color: None,
        }
    }

    #[test]
    fn stamp_geometry_and_transaction_restore() {
        let stamp = StampData {
            center: Point::new(15.0, 20.0),
            width: 30.0,
            height: 10.0,
            rotation: std::f64::consts::FRAC_PI_2,
            opacity: 0.8,
            appearance: appearance(),
        };
        assert!(stamp.hit_test(Point::new(15.0, 30.0), 0.0));
        assert!(!stamp.hit_test(Point::new(25.0, 20.0), 0.0));
        assert!((stamp.paint_bounds().width() - 10.0).abs() < 1e-9);
        let mut doc = Document::default();
        let id = doc.peek_next_element_id();
        let mut add = Transaction::new("stamp");
        add.insert_stamp(id, ElementMeta::default(), stamp.clone());
        let receipt = doc.apply(&add).unwrap();
        assert_eq!(doc.stamp(id).unwrap(), &stamp);
        let redo = doc.apply(&receipt.inverse).unwrap();
        assert!(doc.stamp(id).is_err());
        doc.apply(&redo.inverse).unwrap();
        assert_eq!(doc.stamp(id).unwrap(), &stamp);
    }

    #[test]
    fn stamp_watermark_coexists_with_text_and_old_documents() {
        let mut doc = Document::default();
        let bytes = serde_json::to_vec(&doc).unwrap();
        assert!(!String::from_utf8_lossy(&bytes).contains("stamp_watermark"));
        doc = serde_json::from_slice(&bytes).unwrap();
        let config = StampWatermarkConfig {
            appearance: appearance(),
            size: 80.0,
            opacity: 0.2,
            angle: 25.0,
            gap: 20.0,
        };
        let plain = WatermarkConfig {
            text: "Original".into(),
            ..WatermarkConfig::default()
        };
        let mut add = Transaction::new("two layers");
        add.update_watermark(plain.clone());
        add.update_stamp_watermark(Some(config.clone()));
        doc.apply(&add).unwrap();
        let mut remove = Transaction::new("remove stamp layer");
        remove.update_stamp_watermark(None);
        let receipt = doc.apply(&remove).unwrap();
        assert_eq!(doc.watermark_config(), &plain);
        assert!(doc.stamp_watermark().is_none());
        doc.apply(&receipt.inverse).unwrap();
        assert_eq!(doc.stamp_watermark(), Some(&config));
        assert_eq!(doc.watermark_config(), &plain);
    }
}
