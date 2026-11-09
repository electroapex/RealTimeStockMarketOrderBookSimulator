/**
 * Typed Redux hooks.
 *
 * Pre-typed versions of useDispatch and useSelector that include
 * the correct TypeScript types for the application store.
 */
import { useDispatch, useSelector } from 'react-redux';
/** Typed dispatch hook — use this instead of plain useDispatch. */
export const useAppDispatch = useDispatch;
/** Selector hook — use this instead of plain useSelector. */
export const useAppSelector = useSelector;
