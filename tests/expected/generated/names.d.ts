declare module "ns:native/shared/test" {
import type * as interop from "ns:interop";

export type comparator = interop.FunctionReference<(p1: interop.Pointer | interop.Reference<any> | null, p2: interop.Pointer | interop.Reference<any> | null) => number>;

export type id = number;

export function both_ways(loggers: interop.Pointer | interop.Reference<interop.FunctionReference<(p1: interop.Pointer | interop.Reference<any> | null, p2: interop.Pointer | interop.Reference<any> | null) => void>> | ArrayBufferLike | ArrayBufferView | null): void;

export function pick(p1: day): fruit;

export function set_logger(logger: interop.FunctionReference<(p1: interop.Pointer | interop.Reference<any> | null, p2: interop.Pointer | interop.Reference<any> | null) => void>, context: interop.Pointer | interop.Reference<any> | ArrayBufferLike | ArrayBufferView | null): void;

export function sort(p1: comparator): void;

export function stat(path: string | interop.Pointer | interop.Reference<any> | ArrayBufferLike | ArrayBufferView | null, result: interop.Pointer | interop.Reference<statStruct> | ArrayBufferLike | ArrayBufferView | null): number;

export function takes_later(p1: interop.Pointer | interop.Reference<later> | ArrayBufferLike | ArrayBufferView | null): number;

export function takes_later_too(p1: interop.Pointer | interop.Reference<later> | ArrayBufferLike | ArrayBufferView | null): number;

export function use_both(p1: bothStruct): both;

function _with(_let: interop.Pointer | interop.Reference<_class> | ArrayBufferLike | ArrayBufferView | null, p2: _number, _interface: _string, _function: _delete, p5: number, p6: id): number;
export { _with as with };

var _let: number;
export { _let as let };

export interface both {
	b: number;
}
export var both: interop.StructType<both>;

export interface bothStruct {
	a: number;
}
export var bothStruct: interop.StructType<bothStruct>;

interface _class {
	in: number;
	class: interop.Pointer | interop.Reference<_class> | null;
}
var _class: interop.StructType<_class>;
export { _class as class };

export interface later {
	a: number;
}
export var later: interop.StructType<later>;

interface _number {
	number: number;
}
var _number: interop.StructType<_number>;
export { _number as number };

export interface statStruct {
	size: number;
}
export var statStruct: interop.StructType<statStruct>;

interface _string {
	i: number;
}
var _string: interop.StructType<_string>;
export { _string as string };

export const enum day {
	DAY_1ST = 0,
	DAY_2ND = 1
}

const enum _delete {
	first = 0,
	second = 1
}
export { _delete as delete };

export const enum fruit {
	FRUIT_APPLE = 0,
	FRUIT_PEAR = 3
}

export const enum named {
	NAMED_A = 0,
	NAMED_B = 1
}

export const DAY_1ST: day;

export const DAY_2ND: day;

export const delete_first: _delete;

export const delete_second: _delete;

export const FRUIT_APPLE: fruit;

export const FRUIT_PEAR: fruit;

export const NAMED_A: named;

export const NAMED_B: named;
}

declare module "ns:native" {
	interface NativeModules {
		"ns:native/shared/test": typeof import("ns:native/shared/test");
	}
}
