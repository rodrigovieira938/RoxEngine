# Shader Metadata

Shader metadata is declared with line comments in the shader source:

```slang
// @material PBRLit
// @domain surface

// @blend alpha_blend
// @cull back
// @depth_test less_equal
// @depth_write true

// @permutation USE_NORMAL_MAP
// @permutation QUALITY = LOW, MEDIUM, HIGH

// @tag category=pbr
// @tag render_queue=transparent
// @tag instanced
```

## `@material`

Sets the material name.

```slang
// @material PBRLit
```

## `@domain`

Sets the material domain.

```slang
// @domain surface
```

## `@blend`

Sets the blend mode.

```slang
// @blend alpha_blend
```

Supported values:

- `opaque` (default)
- `alpha_blend`
- `additive`
- `multiply`
- `premultiplied`

## `@cull`

Sets which triangle faces are culled.

```slang
// @cull back
```

Supported values:

- `none`
- `front`
- `back` (default)

## `@depth_test`

Sets the depth comparison mode.

```slang
// @depth_test less_equal
```

Supported values:

- `never`
- `less` (default)
- `equal`
- `less_equal`
- `greater`
- `not_equal`
- `greater_equal`
- `always`

## `@depth_write`

Controls whether the shader writes to the depth buffer.

```slang
// @depth_write true
```

Supported values: `true`, `false`, `1`, `0`, `on`, `off`, `yes`, and `no`.
The default is `true`.

## `@permutation`

Defines shader permutations.

Macro permutations use a name and optional comma-separated values:

```slang
// @permutation USE_NORMAL_MAP
// @permutation QUALITY = LOW, MEDIUM, HIGH
// @permutation SHADOW_MODE = OFF, HARD, SOFT
```

Type permutations specify a permutation name, an interface name, and values:

```slang
// @permutation type MATERIAL_MODEL : IMaterialModel = StandardPBR, ClearCoat
```

## `@tag`

Adds material tags as key/value pairs or standalone flags.

```slang
// @tag category=pbr
// @tag render_queue=transparent
// @tag receives_shadows=true casts_shadows=true
// @tag instanced
```
