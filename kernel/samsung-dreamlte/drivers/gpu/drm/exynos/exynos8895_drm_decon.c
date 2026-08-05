// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * DECON driver for Samsung Exynos8895 (dreamlte/SM-G950F).
 *
 * Unverified on real hardware. Register offsets and sequencing are
 * transcribed from the downstream 4.4 kernel's
 * drivers/video/fbdev/exynos/dpu/{regs-decon.h,regs-dpp.h,decon_reg.c}
 * for the exynos8895-dreamlte board. Unlike exynos7_drm_decon.c/
 * exynos5433_drm_decon.c, this SoC generation splits a "window" across
 * three separate IP blocks/register windows: DECON0 (composition/
 * blending), DPP (per-channel format conversion), and DPU_DMA (buffer
 * fetch). This driver only wires up a single fixed window (window 5,
 * channel G0 - the primary graphics layer) in DSI command mode with a
 * hardware (TE-driven) trigger, matching the downstream decon_f node's
 * default configuration (max_win=6, default_win=5, default_idma=0,
 * psr_mode=2, trig_mode=0). No multi-window compositing, writeback,
 * scaling, color-space conversion or DQE color pipeline is implemented.
 */

#include <linux/clk.h>
#include <linux/component.h>
#include <linux/interrupt.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>

#include <drm/drm_bridge.h>
#include <drm/drm_fourcc.h>
#include <drm/drm_framebuffer.h>
#include <drm/drm_probe_helper.h>
#include <drm/drm_simple_kms_helper.h>
#include <drm/drm_vblank.h>
#include <drm/exynos_drm.h>

#include "exynos_drm_crtc.h"
#include "exynos_drm_drv.h"
#include "exynos_drm_fb.h"
#include "exynos_drm_plane.h"

#define WINDOWS_NR		1
#define DECON_WIN		5
#define DECON_DMA_CH		0

/* ---- DECON0 registers (regs, base 0x12860000) --------------------------- */
#define GLOBAL_CONTROL				0x0000
#define GLOBAL_CONTROL_SRESET			(1 << 28)
#define GLOBAL_CONTROL_OPERATION_MODE_I80IF_F	(1 << 8)
#define GLOBAL_CONTROL_IDLE_STATUS		(1 << 5)
#define GLOBAL_CONTROL_DECON_EN		(1 << 1)
#define GLOBAL_CONTROL_DECON_EN_F		(1 << 0)

#define INTERRUPT_ENABLE			0x0040
#define DPU_FRAME_DONE_INT_EN			(1 << 13)
#define DPU_FRAME_START_INT_EN			(1 << 12)
#define DPU_INT_EN				(1 << 0)

#define INTERRUPT_PENDING			0x004C
#define DPU_FRAME_DONE_INT_PEND			(1 << 13)
#define DPU_FRAME_START_INT_PEND		(1 << 12)

#define SHADOW_REG_UPDATE_REQ			0x0060
#define SHADOW_REG_UPDATE_REQ_GLOBAL		(1 << 31)

#define HW_SW_TRIG_CONTROL			0x0070
#define HW_TRIG_MASK_DECON			(1 << 4)
#define HW_TRIG_EN				(1 << 0)

#define DATA_PATH_CONTROL_0			0x0214
#define WIN_EN_F(_win)				(1 << (4 * (_win) + 0))

#define DATA_PATH_CONTROL_1			0x0218
#define WIN_CHMAP_F(_win, _ch)			(((_ch) & 0x7) << (4 * (_win)))
#define WIN_CHMAP_MASK(_win)			(0x7 << (4 * (_win)))

#define WIN_CONTROL_0(_win)			(0x1000 + ((_win) * 0x30))
#define WIN_ALPHA0_F(_v)			(((_v) & 0xFF) << 16)
#define WIN_FUNC_F(_v)				(((_v) & 0xF) << 8)

#define WIN_START_POSITION(_win)		(0x1008 + ((_win) * 0x30))
#define WIN_STRPTR_Y_F(_v)			(((_v) & 0x3FFF) << 16)
#define WIN_STRPTR_X_F(_v)			(((_v) & 0x3FFF) << 0)

#define WIN_END_POSITION(_win)			(0x100C + ((_win) * 0x30))
#define WIN_ENDPTR_Y_F(_v)			(((_v) & 0x3FFF) << 16)
#define WIN_ENDPTR_X_F(_v)			(((_v) & 0x3FFF) << 0)

/* ---- DPP registers (regs_dpp, base 0x12850000 + 0x1000 * ch) ------------ */
#define DPP_ENABLE				0x0000
#define DPP_SFR_UPDATE_FORCE			(1 << 4)

#define DPP_IMG_SIZE				0x0018
#define DPP_IMG_HEIGHT(_v)			((_v) << 16)
#define DPP_IMG_WIDTH(_v)			((_v) << 0)

/* ---- DPU_DMA / IDMA registers (regs_dma, base 0x128b0000 + 0x1000 * ch) - */
#define IDMA_ENABLE				0x0000
#define IDMA_SFR_UPDATE_FORCE			(1 << 4)

#define IDMA_IN_CON				0x0008
#define IDMA_IMG_FORMAT(_v)			((_v) << 11)
#define IDMA_IMG_FORMAT_XRGB8888		(4)
#define IDMA_IMG_FORMAT_RGB565			(8)

#define IDMA_SRC_SIZE				0x0010
#define IDMA_SRC_HEIGHT(_v)			((_v) << 16)
#define IDMA_SRC_WIDTH(_v)			((_v) << 0)

#define IDMA_SRC_OFFSET				0x0014
#define IDMA_SRC_OFFSET_Y(_v)			((_v) << 16)
#define IDMA_SRC_OFFSET_X(_v)			((_v) << 0)

#define IDMA_IMG_SIZE				0x0018
#define IDMA_IMG_HEIGHT(_v)			((_v) << 16)
#define IDMA_IMG_WIDTH(_v)			((_v) << 0)

#define IDMA_IN_BASE_ADDR_Y			0x0040

struct decon8895_context {
	struct device			*dev;
	struct drm_device		*drm_dev;
	void				*dma_priv;
	struct exynos_drm_crtc		*crtc;
	struct exynos_drm_plane	plane;
	struct exynos_drm_plane_config	plane_config;
	struct drm_encoder		encoder;

	void __iomem			*regs;
	void __iomem			*regs_dpp;
	void __iomem			*regs_dma;

	struct clk			*clk_decon;
	struct clk			*clk_dpp;
	struct clk			*clk_dma;

	struct drm_bridge		*bridge;

	int				irq;
	unsigned long			irq_flags;
	wait_queue_head_t		wait_vsync_queue;
	atomic_t			wait_vsync_event;
};

static const uint32_t decon8895_formats[] = {
	DRM_FORMAT_RGB565,
	DRM_FORMAT_XRGB8888,
};

static void decon8895_wait_for_vblank(struct decon8895_context *ctx)
{
	atomic_set(&ctx->wait_vsync_event, 1);

	if (!wait_event_timeout(ctx->wait_vsync_queue,
				 !atomic_read(&ctx->wait_vsync_event), HZ / 5))
		dev_dbg(ctx->dev, "vblank wait timed out\n");
}

static void decon8895_init(struct decon8895_context *ctx)
{
	u32 val;

	writel(GLOBAL_CONTROL_SRESET, ctx->regs + GLOBAL_CONTROL);

	/* Command mode (I80 interface), matching downstream psr_mode=2. */
	val = GLOBAL_CONTROL_OPERATION_MODE_I80IF_F | GLOBAL_CONTROL_DECON_EN |
	      GLOBAL_CONTROL_DECON_EN_F;
	writel(val, ctx->regs + GLOBAL_CONTROL);

	/* Hardware (TE-driven) trigger, matching downstream trig_mode=0. */
	writel(HW_TRIG_EN, ctx->regs + HW_SW_TRIG_CONTROL);
}

static int decon8895_enable_vblank(struct exynos_drm_crtc *crtc)
{
	struct decon8895_context *ctx = crtc->ctx;

	if (!test_and_set_bit(0, &ctx->irq_flags))
		writel(DPU_INT_EN | DPU_FRAME_DONE_INT_EN,
		       ctx->regs + INTERRUPT_ENABLE);

	return 0;
}

static void decon8895_disable_vblank(struct exynos_drm_crtc *crtc)
{
	struct decon8895_context *ctx = crtc->ctx;

	if (test_and_clear_bit(0, &ctx->irq_flags))
		writel(0, ctx->regs + INTERRUPT_ENABLE);
}

static void decon8895_update_plane(struct exynos_drm_crtc *crtc,
				    struct exynos_drm_plane *plane)
{
	struct exynos_drm_plane_state *state =
		to_exynos_plane_state(plane->base.state);
	struct decon8895_context *ctx = crtc->ctx;
	struct drm_framebuffer *fb = state->base.fb;
	dma_addr_t addr;
	u32 val, fmt;

	switch (fb->format->format) {
	case DRM_FORMAT_RGB565:
		fmt = IDMA_IMG_FORMAT_RGB565;
		break;
	case DRM_FORMAT_XRGB8888:
	default:
		fmt = IDMA_IMG_FORMAT_XRGB8888;
		break;
	}

	/* DPP: format conversion is bypassed for RGB (VG/VGF-only feature). */
	writel(DPP_IMG_WIDTH(fb->width) | DPP_IMG_HEIGHT(fb->height),
	       ctx->regs_dpp + DPP_IMG_SIZE);
	writel(DPP_SFR_UPDATE_FORCE, ctx->regs_dpp + DPP_ENABLE);

	/* DPU_DMA / IDMA: buffer fetch for channel G0. */
	addr = exynos_drm_fb_dma_addr(fb, 0);
	writel(lower_32_bits(addr), ctx->regs_dma + IDMA_IN_BASE_ADDR_Y);
	writel(IDMA_SRC_WIDTH(fb->width) | IDMA_SRC_HEIGHT(fb->height),
	       ctx->regs_dma + IDMA_SRC_SIZE);
	writel(IDMA_SRC_OFFSET_X(0) | IDMA_SRC_OFFSET_Y(0),
	       ctx->regs_dma + IDMA_SRC_OFFSET);
	writel(IDMA_IMG_WIDTH(fb->width) | IDMA_IMG_HEIGHT(fb->height),
	       ctx->regs_dma + IDMA_IMG_SIZE);
	writel(IDMA_IMG_FORMAT(fmt), ctx->regs_dma + IDMA_IN_CON);
	writel(IDMA_SFR_UPDATE_FORCE, ctx->regs_dma + IDMA_ENABLE);

	/* DECON0: bind window DECON_WIN to channel DECON_DMA_CH and enable. */
	val = readl(ctx->regs + DATA_PATH_CONTROL_1);
	val &= ~WIN_CHMAP_MASK(DECON_WIN);
	val |= WIN_CHMAP_F(DECON_WIN, DECON_DMA_CH);
	writel(val, ctx->regs + DATA_PATH_CONTROL_1);

	writel(WIN_STRPTR_X_F(0) | WIN_STRPTR_Y_F(0),
	       ctx->regs + WIN_START_POSITION(DECON_WIN));
	writel(WIN_ENDPTR_X_F(fb->width ? fb->width - 1 : 0) |
	       WIN_ENDPTR_Y_F(fb->height ? fb->height - 1 : 0),
	       ctx->regs + WIN_END_POSITION(DECON_WIN));
	writel(WIN_ALPHA0_F(0xff) | WIN_FUNC_F(0),
	       ctx->regs + WIN_CONTROL_0(DECON_WIN));

	val = readl(ctx->regs + DATA_PATH_CONTROL_0);
	val |= WIN_EN_F(DECON_WIN);
	writel(val, ctx->regs + DATA_PATH_CONTROL_0);

	writel(SHADOW_REG_UPDATE_REQ_GLOBAL, ctx->regs + SHADOW_REG_UPDATE_REQ);
}

static void decon8895_disable_plane(struct exynos_drm_crtc *crtc,
				     struct exynos_drm_plane *plane)
{
	struct decon8895_context *ctx = crtc->ctx;
	u32 val;

	val = readl(ctx->regs + DATA_PATH_CONTROL_0);
	val &= ~WIN_EN_F(DECON_WIN);
	writel(val, ctx->regs + DATA_PATH_CONTROL_0);

	writel(SHADOW_REG_UPDATE_REQ_GLOBAL, ctx->regs + SHADOW_REG_UPDATE_REQ);
}

static void decon8895_atomic_flush(struct exynos_drm_crtc *crtc)
{
	exynos_crtc_handle_event(crtc);
}

static void decon8895_atomic_enable(struct exynos_drm_crtc *crtc)
{
	struct decon8895_context *ctx = crtc->ctx;
	int ret;

	ret = pm_runtime_resume_and_get(ctx->dev);
	if (ret < 0) {
		dev_err(ctx->dev, "failed to enable DECON device\n");
		return;
	}

	decon8895_init(ctx);

	if (test_and_clear_bit(0, &ctx->irq_flags))
		decon8895_enable_vblank(ctx->crtc);
}

static void decon8895_atomic_disable(struct exynos_drm_crtc *crtc)
{
	struct decon8895_context *ctx = crtc->ctx;

	decon8895_disable_plane(crtc, &ctx->plane);
	decon8895_wait_for_vblank(ctx);

	pm_runtime_put_sync(ctx->dev);
}

static const struct exynos_drm_crtc_ops decon8895_crtc_ops = {
	.atomic_enable	= decon8895_atomic_enable,
	.atomic_disable	= decon8895_atomic_disable,
	.enable_vblank	= decon8895_enable_vblank,
	.disable_vblank	= decon8895_disable_vblank,
	.update_plane	= decon8895_update_plane,
	.disable_plane	= decon8895_disable_plane,
	.atomic_flush	= decon8895_atomic_flush,
};

static irqreturn_t decon8895_irq_handler(int irq, void *dev_id)
{
	struct decon8895_context *ctx = dev_id;
	u32 val;

	val = readl(ctx->regs + INTERRUPT_PENDING);
	if (val & DPU_FRAME_DONE_INT_PEND)
		writel(DPU_FRAME_DONE_INT_PEND, ctx->regs + INTERRUPT_PENDING);

	if (!ctx->drm_dev || !drm_dev_has_vblank(ctx->drm_dev))
		return IRQ_HANDLED;

	drm_crtc_handle_vblank(&ctx->crtc->base);

	if (atomic_read(&ctx->wait_vsync_event)) {
		atomic_set(&ctx->wait_vsync_event, 0);
		wake_up(&ctx->wait_vsync_queue);
	}

	return IRQ_HANDLED;
}

static int decon8895_bind(struct device *dev, struct device *master,
			   void *data)
{
	struct decon8895_context *ctx = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;
	struct drm_encoder *encoder = &ctx->encoder;
	int ret;

	ctx->drm_dev = drm_dev;

	ret = exynos_drm_register_dma(drm_dev, dev, &ctx->dma_priv);
	if (ret)
		return ret;

	ctx->plane_config.pixel_formats = decon8895_formats;
	ctx->plane_config.num_pixel_formats = ARRAY_SIZE(decon8895_formats);
	ctx->plane_config.zpos = 0;
	ctx->plane_config.type = DRM_PLANE_TYPE_PRIMARY;

	ret = exynos_plane_init(drm_dev, &ctx->plane, 0, &ctx->plane_config);
	if (ret)
		goto err_unregister_dma;

	ctx->crtc = exynos_drm_crtc_create(drm_dev, &ctx->plane.base,
					    EXYNOS_DISPLAY_TYPE_LCD,
					    &decon8895_crtc_ops, ctx);
	if (IS_ERR(ctx->crtc)) {
		ret = PTR_ERR(ctx->crtc);
		goto err_unregister_dma;
	}

	ret = drm_simple_encoder_init(drm_dev, encoder, DRM_MODE_ENCODER_DSI);
	if (ret)
		goto err_unregister_dma;

	encoder->possible_crtcs = drm_crtc_mask(&ctx->crtc->base);

	ret = drm_bridge_attach(encoder, ctx->bridge, NULL, 0);
	if (ret)
		goto err_unregister_dma;

	return 0;

err_unregister_dma:
	exynos_drm_unregister_dma(drm_dev, dev, &ctx->dma_priv);
	return ret;
}

static void decon8895_unbind(struct device *dev, struct device *master,
			      void *data)
{
	struct decon8895_context *ctx = dev_get_drvdata(dev);

	decon8895_atomic_disable(ctx->crtc);
	exynos_drm_unregister_dma(ctx->drm_dev, dev, &ctx->dma_priv);
}

static const struct component_ops decon8895_component_ops = {
	.bind	= decon8895_bind,
	.unbind	= decon8895_unbind,
};

static int decon8895_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct decon8895_context *ctx;
	struct device_node *bridge_node;
	int ret;

	if (!dev->of_node)
		return -ENODEV;

	ctx = devm_kzalloc(dev, sizeof(*ctx), GFP_KERNEL);
	if (!ctx)
		return -ENOMEM;

	ctx->dev = dev;

	ctx->regs = devm_platform_ioremap_resource_byname(pdev, "decon0");
	if (IS_ERR(ctx->regs))
		return PTR_ERR(ctx->regs);

	ctx->regs_dpp = devm_platform_ioremap_resource_byname(pdev, "dpp");
	if (IS_ERR(ctx->regs_dpp))
		return PTR_ERR(ctx->regs_dpp);

	ctx->regs_dma = devm_platform_ioremap_resource_byname(pdev, "dma");
	if (IS_ERR(ctx->regs_dma))
		return PTR_ERR(ctx->regs_dma);

	ctx->clk_decon = devm_clk_get(dev, "aclk_decon");
	if (IS_ERR(ctx->clk_decon))
		return PTR_ERR(ctx->clk_decon);

	ctx->clk_dpp = devm_clk_get(dev, "aclk_dpp");
	if (IS_ERR(ctx->clk_dpp))
		return PTR_ERR(ctx->clk_dpp);

	ctx->clk_dma = devm_clk_get(dev, "aclk_dma");
	if (IS_ERR(ctx->clk_dma))
		return PTR_ERR(ctx->clk_dma);

	bridge_node = of_parse_phandle(dev->of_node, "samsung,bridge", 0);
	if (!bridge_node)
		return -ENODEV;

	ctx->bridge = of_drm_find_bridge(bridge_node);
	of_node_put(bridge_node);
	if (!ctx->bridge)
		return -EPROBE_DEFER;

	ctx->irq = platform_get_irq(pdev, 0);
	if (ctx->irq < 0)
		return ctx->irq;

	ret = devm_request_irq(dev, ctx->irq, decon8895_irq_handler, 0,
				"exynos8895-decon", ctx);
	if (ret) {
		dev_err(dev, "irq request failed\n");
		return ret;
	}

	init_waitqueue_head(&ctx->wait_vsync_queue);
	atomic_set(&ctx->wait_vsync_event, 0);

	platform_set_drvdata(pdev, ctx);

	pm_runtime_enable(dev);

	ret = component_add(dev, &decon8895_component_ops);
	if (ret) {
		pm_runtime_disable(dev);
		return ret;
	}

	return 0;
}

static void decon8895_remove(struct platform_device *pdev)
{
	pm_runtime_disable(&pdev->dev);
	component_del(&pdev->dev, &decon8895_component_ops);
}

static int decon8895_suspend(struct device *dev)
{
	struct decon8895_context *ctx = dev_get_drvdata(dev);

	clk_disable_unprepare(ctx->clk_dma);
	clk_disable_unprepare(ctx->clk_dpp);
	clk_disable_unprepare(ctx->clk_decon);

	return 0;
}

static int decon8895_resume(struct device *dev)
{
	struct decon8895_context *ctx = dev_get_drvdata(dev);
	int ret;

	ret = clk_prepare_enable(ctx->clk_decon);
	if (ret)
		return ret;

	ret = clk_prepare_enable(ctx->clk_dpp);
	if (ret)
		goto err_dpp;

	ret = clk_prepare_enable(ctx->clk_dma);
	if (ret)
		goto err_dma;

	return 0;

err_dma:
	clk_disable_unprepare(ctx->clk_dpp);
err_dpp:
	clk_disable_unprepare(ctx->clk_decon);
	return ret;
}

static DEFINE_RUNTIME_DEV_PM_OPS(decon8895_pm_ops, decon8895_suspend,
				  decon8895_resume, NULL);

static const struct of_device_id decon8895_of_match[] = {
	{ .compatible = "samsung,exynos8895-decon" },
	{},
};
MODULE_DEVICE_TABLE(of, decon8895_of_match);

struct platform_driver decon8895_driver = {
	.probe		= decon8895_probe,
	.remove		= decon8895_remove,
	.driver		= {
		.name		= "exynos8895-decon",
		.pm		= pm_ptr(&decon8895_pm_ops),
		.of_match_table	= decon8895_of_match,
	},
};
