# YuZora minimal lights-HAL build product.
#
# Build-only product for the single-module lights HAL build. Inherits only
# the bare AOSP arm64 product scaffolding (no device tree, no vendor blobs,
# no kernel) so `lunch yuzora_lights-userdebug` works with the minimal
# manifest. The HAL itself is vendor: true, so it lands in /vendor.

$(call inherit-product, $(SRC_TARGET_DIR)/product/aosp_arm64.mk)

PRODUCT_NAME := yuzora_lights
PRODUCT_DEVICE := yuzora_lights
PRODUCT_BRAND := YuZora
PRODUCT_MODEL := Lights HAL build product
PRODUCT_MANUFACTURER := YuZora

# The HAL is a vendor module; the product must be a vendor build for the
# module to be installable. aosp_arm64.mk already sets the product to
# vendor via its base inheritance; nothing else is needed here.

# Run #314 fix: the inherited AOSP base product
# (build/make/target/product/base_system.mk, via aosp_arm64.mk)
# lists 34 host tools in PRODUCT_HOST_PACKAGES that do not exist
# as host modules in this minimal tree (their sources live in
# unsynced projects — art, frameworks/base, external/* — or pruned
# subtrees), so build/make/core/main.mk's
# "includes non-existent modules in PRODUCT_HOST_PACKAGES" check
# fails the build (runs #313/#314, main.mk:1136, 34 offending
# entries). Five of the 34 are already phony stubs from the #312
# fix (e2fsck, fsck.f2fs, lpdump, mkfs.erofs, tune2fs) and STILL
# fail the check — a phony stub satisfies the required-modules
# check (ALL_MODULES.PATH) but NOT this one, which tests
# ALL_MODULES.<m>.REQUIRED_FROM_HOST or a host INSTALLED path
# (base_rules.mk: a phony requires nothing and installs nothing).
# Stubbing cannot fix this check, so drop the 34 names from the
# product list instead. None of them is needed for the build-only
# lights HAL (the build target is the single module
# android.hardware.light-service.samsung). The five names from
# base_system.mk's list that ARE defined as host modules in this
# tree (fastboot, fsck.erofs, mke2fs, pbtombstone, resize2fs)
# stay in the list.
PRODUCT_HOST_PACKAGES := $(filter-out \
    BugReport adb adevice ahat atest bcc bit dexdump dexlist \
    dump.erofs e2fsck flags_health_check fsck.f2fs hprof-conv \
    icu-data_host_i18n_apex idmap2 incident_report ld.mc lpdump \
    mkfs.erofs oatdump sgdisk sqlite3 tinyplay tune2fs \
    tz_version_host tz_version_host_tzdata_apex tzdata_host \
    tzdata_host_tzdata_apex tzdata_icu_res_files_host_prebuilts \
    tzlookup.xml_host_tzdata_apex unwind_info unwind_reg_info \
    unwind_symbols, \
    $(PRODUCT_HOST_PACKAGES))
