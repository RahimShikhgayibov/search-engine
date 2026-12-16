/**
 * The frame around every page: a top bar with the app name and navigation.
 * <Outlet /> is where React Router renders the current page.
 */
import { Link, NavLink, Outlet } from 'react-router'
import styles from './Layout.module.css'

const navLinkClass = ({ isActive }: { isActive: boolean }) =>
  isActive ? `${styles.navLink} ${styles.active}` : styles.navLink

export function Layout() {
  return (
    <>
      <header className={styles.bar}>
        <div className={styles.inner}>
          <Link to="/" className={styles.brand}>
            Search Engine
          </Link>
          <nav aria-label="Main" className={styles.nav}>
            {/* `end`: only active on "/" itself, not on every page below it. */}
            <NavLink to="/" end className={navLinkClass}>
              Search
            </NavLink>
            <NavLink to="/sources" className={navLinkClass}>
              Sources
            </NavLink>
          </nav>
        </div>
      </header>
      <Outlet />
    </>
  )
}
