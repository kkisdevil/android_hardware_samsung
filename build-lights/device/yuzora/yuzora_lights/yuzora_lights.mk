# YuZora minimal lights-HAL build product.
#
# Build-only product for the single-module lights HAL build. Inherits only
# the bare AOSP arm64 product scaffolding (no device tree, no vendor blobs,
# no kernel) so `lunch yuzora_lights-userdebug` works with the minimal
# manifest. The HAL itself is vendor: true, so it lands in /vendor.

$(call inherit-product, $(SRC_TARGET_DIR)/product/aosp_arm64.mk)

# Run #322 fix: export the hardware/samsung Soong namespace to Make.
# The HAL is in the hardware/samsung namespace (soong_namespace in
# hardware/samsung/Android.bp); Soong exports to Make ONLY the namespaces
# in PRODUCT_SOONG_NAMESPACES (+ root). Without this, `m <module>` fails
# with "ninja: unknown target" although Soong parses the module fine
# (run #322: Soong 114/114, ckati 121/121+124/124, then ninja unknown
# target). PRODUCT_PACKAGES is not the fix — Make visibility is.
PRODUCT_SOONG_NAMESPACES += hardware/samsung

PRODUCT_NAME := yuzora_lights
PRODUCT_DEVICE := yuzora_lights
PRODUCT_BRAND := YuZora
PRODUCT_MODEL := Lights HAL build product
PRODUCT_MANUFACTURER := YuZora

# The HAL is a vendor module; the product must be a vendor build for the
# module to be installable. aosp_arm64.mk already sets the product to
# vendor via its base inheritance; nothing else is needed here.

# Run #316 fix: this file must NOT assign PRODUCT_HOST_PACKAGES.
# The run #314 filter-out (a PRODUCT_HOST_PACKAGES filter-out
# assignment after the inherit-product line) was a NO-OP: runs
# #315/#316 failed on the identical 34 entries (main.mk:1136)
# although the installed device mk HAD the filter line. AOSP
# product config defers inheritance — core/product.mk
# inherit-product only appends an @inherit:<path> tag to every
# product variable, and core/node_fns.mk import-nodes expands the
# tags later — so when this file runs, PRODUCT_HOST_PACKAGES holds
# only the @inherit: tag and the inherited names arrive AFTER any
# filter here runs. A device-mk filter can NEVER remove inherited
# names. The 34 unbuildable host tools (base_system.mk "Host tools
# to install" + media_system.mk fsck.f2fs + generic_system.mk
# tinyplay) are removed AT THEIR SOURCE by the prune step
# (prune_host_packages.py on build/make/target/product/*.mk); the
# pre-build guard re-checks the whole tree. The 5 names that ARE
# defined host modules (fastboot, fsck.erofs, mke2fs, pbtombstone,
# resize2fs) stay listed. The Verify step fails if this file ever
# assigns PRODUCT_HOST_PACKAGES again.
