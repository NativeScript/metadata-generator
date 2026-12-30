declare module "ns:native/shared/test" {
import type * as interop from "ns:interop";

export function by_value(point: base_point, color: base_color): base_point;

export function exported_and_inline(a: number): number;

export function integers(a: number, b: number, c: number, d: number, e: number, f: number, g: number): number;

export function names_later(count: number, text: string | interop.Pointer | interop.Reference<any> | ArrayBufferLike | ArrayBufferView | null): number;

export function newer(): number;

export function no_prototype(): number;

export function open_opaque(): interop.Pointer | interop.Reference<any> | null;

export function parameters_decay(array: interop.Pointer | interop.Reference<number> | ArrayBufferLike | ArrayBufferView | null, matrix: interop.Pointer | interop.Reference<interop.Reference<number>> | ArrayBufferLike | ArrayBufferView | null, callback: interop.FunctionReference<(p1: number) => number>): void;

export function plain_char(a: number, b: number): number;

export function prototype_later(value: number): number;

export function renamed(): number;

export function returns_function(which: number): interop.FunctionReference<(p1: interop.Pointer | interop.Reference<any> | null) => number>;

export function set_callback(callback: interop.FunctionReference<(p1: interop.Pointer | interop.Reference<any> | null, p2: number) => number>): interop.FunctionReference<(p1: interop.Pointer | interop.Reference<any> | null, p2: number) => number>;

export function set_logger(logger: interop.Pointer | interop.Reference<any> | ArrayBufferLike | ArrayBufferView | null, context: interop.Pointer | interop.Reference<any> | ArrayBufferLike | ArrayBufferView | null): void;

export function sizes(a: number, b: number): number;

export function strings(out: string | interop.Pointer | interop.Reference<any> | ArrayBufferLike | ArrayBufferView | null, list: interop.Pointer | interop.Reference<interop.Pointer | interop.Reference<any> | null> | ArrayBufferLike | ArrayBufferView | null, end: interop.Pointer | interop.Reference<interop.Pointer | interop.Reference<any> | null> | ArrayBufferLike | ArrayBufferView | null): interop.Pointer | interop.Reference<any> | null;

export function takes_nothing(): void;

export function wide_integer(value: interop.Pointer | interop.Reference<any> | ArrayBufferLike | ArrayBufferView | null): void;

export var counters: interop.Reference<number>;

export var library_info: { major: number; minor: number; };

export var library_version: number;

export interface alias {
	a: number;
}
export var alias: interop.StructType<alias>;

export interface aligned {
	a: number;
	b: number;
}
export var aligned: interop.StructType<aligned>;

export interface aligned_whole {
	a: number;
}
export var aligned_whole: interop.StructType<aligned_whole>;

export interface base_point {
	x: number;
	y: number;
}
export var base_point: interop.StructType<base_point>;

export interface bits {
	a: number;
	b: number;
	c: number;
	d: number;
}
export var bits: interop.StructType<bits>;

export interface empty {
}
export var empty: interop.StructType<empty>;

export interface flexible {
	count: number;
	values: interop.Reference<number>;
}
export var flexible: interop.StructType<flexible>;

export interface inner {
	c: number;
}
export var inner: interop.StructType<inner>;

export interface list {
	next: interop.Pointer | interop.Reference<list> | null;
	where: base_point;
	owner: interop.Pointer | interop.Reference<any> | null;
}
export var list: interop.StructType<list>;

export interface matrix {
	m: interop.Reference<interop.Reference<number>>;
	names: interop.Reference<interop.Pointer | interop.Reference<any> | null>;
}
export var matrix: interop.StructType<matrix>;

export interface nested {
	kind: number;
	data: { i: number; d: number; };
	points: interop.Reference<{ x: number; y: number; }>;
	more: interop.Pointer | interop.Reference<{ x: number; y: number; }> | null;
	unnamed_i: number;
	low: number;
	high: number;
	named: inner;
	state: number;
}
export var nested: interop.StructType<nested>;

interface _number {
	i: number;
	f: number;
	d: number;
	bytes: interop.Reference<number>;
}
var _number: interop.StructType<_number>;
export { _number as number };

export interface packed {
	a: number;
	b: number;
}
export var packed: interop.StructType<packed>;

export interface packed_bits {
	a: number;
	b: number;
}
export var packed_bits: interop.StructType<packed_bits>;

export interface packed_to_2 {
	a: number;
	b: number;
	c: number;
}
export var packed_to_2: interop.StructType<packed_to_2>;

export interface plain {
	a: number;
	size: number;
	time: number;
	l: number;
}
export var plain: interop.StructType<plain>;

export interface size_t2 {
	width: number;
	height: number;
}
export var size_t2: interop.StructType<size_t2>;

export interface union_pointer {
	a: number;
}
export var union_pointer: interop.StructType<union_pointer>;

export const enum base_color {
	BASE_RED = 0,
	BASE_GREEN = 5
}

export const enum color {
	RED = 0,
	GREEN = 5,
	BLUE = 6
}

export const enum mode {
	MODE_A = 1,
	MODE_B = 2
}

export const enum negative {
	MINUS = -1,
	PLUS = 1
}

export const enum unsigned_32 {
	TOP_BIT = 2147483648
}

export const enum wide {
	WIDE_LOW = 1,
	WIDE_HIGH = 9223372036854775807
}

export const enum wide_unsigned {
	WIDE_MAX = -1
}

export const BASE_RED: base_color;

export const BASE_GREEN: base_color;

export const RED: color;

export const GREEN: color;

export const BLUE: color;

export const MODE_A: mode;

export const MODE_B: mode;

export const MINUS: negative;

export const PLUS: negative;

export const TOP_BIT: unsigned_32;

export const WIDE_LOW: wide;

export const WIDE_HIGH: wide;

export const WIDE_MAX: wide_unsigned;

export const AFTER_UNBALANCED: number;

export const BEFORE_UNBALANCED: number;

export const CALLED: number;

export const CAST: number;

export const CHARACTER: number;

export const ENUM_VALUE: number;

export const FLAG: number;

export const HUGE: number;

export const JOINED: string;

export const MAX_U64: number;

export const MINUS_INFINITY: number;

export const MIN_I64: number;

export const NAME: string;

export const NEGATIVE: number;

export const NESTED_A: number;

export const NESTED_B: number;

export const NOT_A_NUMBER: number;

export const OTHER_MACRO: number;

export const SIZE_OF_LONG: number;

export const TENTH: number;

export const TENTH_F: number;

export const UNNAMED_BIG: number;

export const UNNAMED_ONE: number;

export const ZERO: number;

export const static_double: number;

export const static_int: number;

export const static_text: string;
}

declare module "ns:native" {
	interface NativeModules {
		"ns:native/shared/test": typeof import("ns:native/shared/test");
	}
}
