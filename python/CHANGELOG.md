# Changelog

## [0.2.0](https://github.com/Darkbriks/TLOR/compare/tlor-python-bindings-v0.1.0...tlor-python-bindings-v0.2.0) (2026-12-12)


### ⚠ BREAKING CHANGES

* a NULL state in C, and state=None or State.initial in Python, now stand for the instance's initial levels instead of empty containers; TLOR starts from the data unless given --initial-fill 0.

### Features

* add `insert_nearby` method to improve route planning by adding uncollected points close to existing routes ([#12](https://github.com/Darkbriks/TLOR/issues/12)) ([160dd42](https://github.com/Darkbriks/TLOR/commit/160dd421ff5f0ba69081caad3aa76e1cfa97c87a))
* initial and final fill ([#25](https://github.com/Darkbriks/TLOR/issues/25)) ([3b9d9e0](https://github.com/Darkbriks/TLOR/commit/3b9d9e06949612f8a098e84333a609914be2ce45))
* periodic schedule ([#21](https://github.com/Darkbriks/TLOR/issues/21)) ([3be12fa](https://github.com/Darkbriks/TLOR/commit/3be12fa17347675bdd6384c189ffca3d5d04c772))

## 0.1.0 (2026-12-01)


### ⚠ BREAKING CHANGES

* solver library ([#5](https://github.com/Darkbriks/TLOR/issues/5))

### Features

* solver library ([#5](https://github.com/Darkbriks/TLOR/issues/5)) ([029a36e](https://github.com/Darkbriks/TLOR/commit/029a36e61805bc39c504c3f279f21de3ccf1dfdf))
