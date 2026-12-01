use std::ffi::c_char;

use snow_draw_engine_core::Point;
use snow_draw_engine_document::{StampAppearance, StampContent, StampData, StampWatermarkConfig};

use crate::abi::handles::*;
use crate::abi::types::{SnowColorRgba8, SnowError};

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SnowStampAppearance {
    pub content: *const c_char,
    pub font: *const c_char,
    pub content_len: u32,
    pub font_len: u32,
    pub color: SnowColorRgba8,
    pub border: SnowColorRgba8,
    pub is_image: u8,
    pub has_border: u8,
    pub image_aspect_ratio: f64,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SnowStampWatermark {
    pub appearance: SnowStampAppearance,
    pub size: f64,
    pub opacity: f64,
    pub angle: f64,
    pub gap: f64,
}

unsafe fn stamp_string(ptr: *const c_char, length: u32, limit: u32) -> Result<String, SnowError> {
    if length == 0 {
        return Ok(String::new());
    }
    if ptr.is_null() || length > limit {
        return Err(SnowError::InvalidArgument);
    }
    let bytes = unsafe { std::slice::from_raw_parts(ptr.cast::<u8>(), length as usize) };
    String::from_utf8(bytes.to_vec()).map_err(|_| SnowError::InvalidArgument)
}

unsafe fn appearance(raw: SnowStampAppearance) -> Result<StampAppearance, SnowError> {
    let text = unsafe { stamp_string(raw.content, raw.content_len, 1024)? };
    let content = if raw.is_image != 0 {
        StampContent::Image {
            image_key: text,
            aspect_ratio: raw.image_aspect_ratio,
        }
    } else {
        let font_family = unsafe { stamp_string(raw.font, raw.font_len, 512)? };
        StampContent::Text {
            text,
            font_family,
            color: raw.color.into(),
        }
    };
    Ok(StampAppearance {
        content,
        border_color: (raw.has_border != 0).then(|| raw.border.into()),
    })
}

/// # Safety
/// Handles and appearance buffers must be valid for the duration of the call.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn snow_viewport_place_stamp(
    runtime: SnowRuntime,
    viewport: SnowViewport,
    raw: *const SnowStampAppearance,
    x: f64,
    y: f64,
    width: f64,
    height: f64,
    rotation: f64,
    opacity: f64,
    changed: *mut SnowChangedViewportList,
) -> SnowError {
    ffi_error(|| {
        if raw.is_null() || changed.is_null() {
            return SnowError::InvalidArgument;
        }
        ffi_status(with_runtime_viewport_mut(
            runtime,
            viewport,
            |runtime, id| {
                let appearance = unsafe { appearance(*raw)? };
                let stamp = StampData {
                    center: Point::new(x, y),
                    width,
                    height,
                    rotation,
                    opacity,
                    appearance,
                };
                let result = runtime.place_stamp(id, stamp).map_err(SnowError::from)?;
                write_changed_viewports(changed, result.changed_viewports);
                Ok(())
            },
        ))
    })
}

/// # Safety
/// Handles and non-null configuration buffers must be valid for the call.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn snow_viewport_set_stamp_watermark(
    runtime: SnowRuntime,
    viewport: SnowViewport,
    raw: *const SnowStampWatermark,
    changed: *mut SnowChangedViewportList,
) -> SnowError {
    ffi_error(|| {
        if changed.is_null() {
            return SnowError::InvalidArgument;
        }
        ffi_status(with_runtime_viewport_mut(
            runtime,
            viewport,
            |runtime, id| {
                let config = unsafe { raw.as_ref() }
                    .map(|raw| {
                        Ok::<_, SnowError>(StampWatermarkConfig {
                            appearance: unsafe { appearance(raw.appearance)? },
                            size: raw.size,
                            opacity: raw.opacity,
                            angle: raw.angle,
                            gap: raw.gap,
                        })
                    })
                    .transpose()?;
                let result = runtime
                    .set_stamp_watermark(id, config)
                    .map_err(SnowError::from)?;
                write_changed_viewports(changed, result.changed_viewports);
                Ok(())
            },
        ))
    })
}

/// # Safety
/// The handle and output must be valid. Returned strings borrow the patch.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn snow_patch_get_stamp_watermark(
    patch: SnowPatchHandle,
    out: *mut SnowStampWatermark,
    active: *mut u8,
) -> SnowError {
    ffi_error(|| {
        if out.is_null() || active.is_null() {
            return SnowError::InvalidArgument;
        }
        ffi_status(with_patch_ref(patch, |patch| {
            let Some(view) = &patch.payload.stamp_watermark else {
                write_out(active, 0);
                return Ok(());
            };
            write_out(
                out,
                SnowStampWatermark {
                    appearance: SnowStampAppearance {
                        content: view.content.as_ptr().cast(),
                        font: view.font.as_ptr().cast(),
                        content_len: view.content_len,
                        font_len: view.font_len,
                        color: view.color.into(),
                        border: view.border.unwrap_or_default().into(),
                        is_image: u8::from(view.image_aspect_ratio.is_some()),
                        has_border: u8::from(view.border.is_some()),
                        image_aspect_ratio: view.image_aspect_ratio.unwrap_or(1.0),
                    },
                    size: view.size,
                    opacity: view.opacity,
                    angle: view.angle,
                    gap: view.gap,
                },
            );
            write_out(active, 1);
            Ok(())
        }))
    })
}

/// # Safety
/// The runtime and output pointer must be valid. The caller owns returned bytes.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn snow_runtime_stamp_session_assets(
    runtime: SnowRuntime,
    out: *mut SnowSerializedBytes,
) -> SnowError {
    ffi_error(|| {
        if out.is_null() {
            return SnowError::InvalidArgument;
        }
        ffi_status(with_runtime_ref(runtime, |runtime| {
            let bytes = runtime.stamp_session_assets();
            write_out(
                out,
                Box::into_raw(Box::new(SnowSerializedBytesImpl { bytes })),
            );
            Ok(())
        }))
    })
}

#[cfg(all(test, target_pointer_width = "64"))]
mod tests {
    use super::*;

    #[test]
    fn stamp_layout_matches_64_bit_c_abi() {
        assert_eq!(std::mem::size_of::<SnowStampAppearance>(), 48);
        assert_eq!(
            std::mem::offset_of!(SnowStampAppearance, image_aspect_ratio),
            40
        );
        assert_eq!(std::mem::size_of::<SnowStampWatermark>(), 80);
        assert_eq!(std::mem::offset_of!(SnowStampWatermark, gap), 72);
    }
}
