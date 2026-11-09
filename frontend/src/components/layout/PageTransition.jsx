/**
 * PageTransition — subtle GSAP entrance for route changes.
 *
 * Fades and lifts the incoming page into view. Motion is quick and
 * restrained so it never competes with the actual content.
 */
import { useEffect, useRef } from 'react';
import { useLocation } from 'react-router-dom';
import gsap from 'gsap';
export function PageTransition({ children }) {
    const location = useLocation();
    const containerRef = useRef(null);
    useEffect(() => {
        const el = containerRef.current;
        if (!el)
            return;
        const tween = gsap.fromTo(el, { autoAlpha: 0, y: 10 }, { autoAlpha: 1, y: 0, duration: 0.35, ease: 'power2.out' });
        return () => {
            tween.kill();
        };
    }, [location.pathname]);
    return <div ref={containerRef}>{children}</div>;
}
