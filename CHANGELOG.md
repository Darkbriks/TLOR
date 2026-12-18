# Changelog

## [0.3.1](https://github.com/Darkbriks/TLOR/compare/tlor-library-v0.3.0...tlor-library-v0.3.1) (2026-12-18)


### Features

* integrate week_policy method for weekly scheduling ([#22](https://github.com/Darkbriks/TLOR/issues/22)) ([9b71384](https://github.com/Darkbriks/TLOR/commit/9b713848e8e9bad6d419ce24660b2d430bff5484))
* **schedule:** add weekly_clustered method ([82c2fce](https://github.com/Darkbriks/TLOR/commit/82c2fce442d75c387d741362adf1d7a06ddf8605))
* **schedule:** rename week_policy to weekly_proximity and week_policy2 to weekly_balanced ([af6e01d](https://github.com/Darkbriks/TLOR/commit/af6e01dcf7cd2981bc78ec7c1e8d98c6e5c2e5fd))


### Bug Fixes

* **routing:** make clarke_wright return its routes when the fleet is short ([be820e4](https://github.com/Darkbriks/TLOR/commit/be820e462173f2ca5c0631e4668b86992a79bf06))
* **routing:** register clarke_wright and make its test build (close [#31](https://github.com/Darkbriks/TLOR/issues/31)) ([8d3c9fe](https://github.com/Darkbriks/TLOR/commit/8d3c9fe8a54f1b6ff8052162cc9f9cb5cfd9b134))
* **schedule:** make weekly_balanced keep the fewest visits ([ecbdd77](https://github.com/Darkbriks/TLOR/commit/ecbdd774d796fefe5b170ab573e77d0dbe7cc50b))

## [0.3.0](https://github.com/Darkbriks/TLOR/compare/tlor-library-v0.2.0...tlor-library-v0.3.0) (2026-12-12)


### ⚠ BREAKING CHANGES

* a NULL state in C, and state=None or State.initial in Python, now stand for the instance's initial levels instead of empty containers; TLOR starts from the data unless given --initial-fill 0.

### Features

* add release binaries workflow and packaging configuration ([#23](https://github.com/Darkbriks/TLOR/issues/23)) ([ada08c7](https://github.com/Darkbriks/TLOR/commit/ada08c71dd64df4534a7bc2cb4f5b2153f81b4fd))
* initial and final fill ([#25](https://github.com/Darkbriks/TLOR/issues/25)) ([3b9d9e0](https://github.com/Darkbriks/TLOR/commit/3b9d9e06949612f8a098e84333a609914be2ce45))

## [0.2.0](https://github.com/Darkbriks/TLOR/compare/tlor-library-v0.1.2...tlor-library-v0.2.0) (2026-12-11)


### ⚠ BREAKING CHANGES

* downgrade C++ version from 23 to 20 to support latest version of ortools

### Features

* add ortools support ([ad5b509](https://github.com/Darkbriks/TLOR/commit/ad5b509ea2fccc7a98649d6c739e5b540ddbddc3))
* add support for JSON configuration file in command line options ([#19](https://github.com/Darkbriks/TLOR/issues/19)) ([bec3b07](https://github.com/Darkbriks/TLOR/commit/bec3b071c81e3e877ad8b3fc91915fd212a123a5))
* downgrade C++ version from 23 to 20 to support latest version of ortools ([8ba83e7](https://github.com/Darkbriks/TLOR/commit/8ba83e7b2f102f60b5f438df052a1ba3770c8c60))
* implement weekPolicy class for task scheduling ([4fe556e](https://github.com/Darkbriks/TLOR/commit/4fe556e714098efe1fbfedf715e31191fc15cd74))
* periodic schedule ([#21](https://github.com/Darkbriks/TLOR/issues/21)) ([3be12fa](https://github.com/Darkbriks/TLOR/commit/3be12fa17347675bdd6384c189ffca3d5d04c772))


### Bug Fixes

* add missing file required for json tests ([633344e](https://github.com/Darkbriks/TLOR/commit/633344e89c6d54392cf13f903662a6ddf9d8f824))
* create directory for ortools runtime files before copying ([021c13b](https://github.com/Darkbriks/TLOR/commit/021c13b804468366fd0c8096b398f574211292c0))
* update Windows preset configuration and Visual Studio requirements ([139d2ca](https://github.com/Darkbriks/TLOR/commit/139d2ca003d298a11c6bdbe71b86cda90fa269a3))

## [0.1.2](https://github.com/Darkbriks/TLOR/compare/tlor-library-v0.1.1...tlor-library-v0.1.2) (2026-12-02)


### Features

* add `insert_nearby` method to improve route planning by adding uncollected points close to existing routes ([#12](https://github.com/Darkbriks/TLOR/issues/12)) ([160dd42](https://github.com/Darkbriks/TLOR/commit/160dd421ff5f0ba69081caad3aa76e1cfa97c87a))

## [0.1.1](https://github.com/Darkbriks/TLOR/compare/tlor-library-v0.1.0...tlor-library-v0.1.1) (2026-12-01)


### Features

* results viewer ([#9](https://github.com/Darkbriks/TLOR/issues/9)) ([737ff4e](https://github.com/Darkbriks/TLOR/commit/737ff4e80bfd877f61949be09acffe4a993062de))

## 0.1.0 (2026-12-01)


### ⚠ BREAKING CHANGES

* solver library ([#5](https://github.com/Darkbriks/TLOR/issues/5))

### Features

* Add basic placeholder code for cpp ([2829c1e](https://github.com/Darkbriks/TLOR/commit/2829c1e06d9848a4d06e169ae56cf570a9ee2085))
* add greedy algorithm implementation and related files ([ad79db6](https://github.com/Darkbriks/TLOR/commit/ad79db66ff94e02099e249a29dc978c421d77262))
* astro configuration ([#1](https://github.com/Darkbriks/TLOR/issues/1)) ([ef21901](https://github.com/Darkbriks/TLOR/commit/ef2190152bdba95e0e848eceb7319e9a357c215b))
* **data:** add mariia work ([#2](https://github.com/Darkbriks/TLOR/issues/2)) ([130985e](https://github.com/Darkbriks/TLOR/commit/130985e5f1740a84267227c72d667bc928d58f54))
* solver library ([#5](https://github.com/Darkbriks/TLOR/issues/5)) ([029a36e](https://github.com/Darkbriks/TLOR/commit/029a36e61805bc39c504c3f279f21de3ccf1dfdf))
